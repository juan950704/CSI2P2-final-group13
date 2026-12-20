#ifndef VIEWMANAGER_H_INCLUDED
#define VIEWMANAGER_H_INCLUDED

#include <map>
#include <set>
#include <vector>
#include <string>
#include <memory>
#include "View.h"
#include "Inventory.h"
#include "Closeup.h"
#include "Item.h"

struct ALLEGRO_FONT;
struct ShelfBox; // 層架上的小箱子，定義在 ViewManager.cpp

// 遊戲進度的旗標名稱（ViewManager::set_flag / flag），房間的畫面和特寫都會看這些旗標決定要畫什麼
namespace GameFlag {
	constexpr const char *battery1 = "battery1_in"; // 第一顆魔方（隔間一東北角）的電池座已經放了電池
	constexpr const char *door12 = "door12_open";   // 隔間一、二之間的門已經打開
	constexpr const char *door12_unlocked = "door12_unlocked"; // 隔間門（第 3 面）的鎖已經用鑰匙打開
	constexpr const char *poster_peeled = "door_poster_peeled"; // 隔間門背面的三原色海報已經撕下來
	constexpr const char *door12_half = "door12_half"; // 隔間門只開 45 度（往隔間一）；海報撕掉後點門板在全開和 45 度之間切換
	constexpr const char *safe_key_taken = "safe_key_taken"; // 308 密碼櫃裡的金色鑰匙撿走了
	constexpr const char *shelf_safe_open = "shelf_safe_open"; // 隔間一東北角層架上的密碼櫃打開了（密碼 308）
	constexpr const char *computer_on = "computer_on"; // 數字鍵盤輸入 634 + Enter，電腦打開
	// 第二顆魔方（隔間二東南角）牆上的兩格電池座：左格、右格各放了電池（一次放一顆，先放左格）
	constexpr const char *battery2_left = "battery2_left_in", *battery2_right = "battery2_right_in";
}

// 電池類的道具（兩顆電池的道具 id 不一樣，但對電池座的用法共通）：電池座判斷「是不是電池」都用這個
namespace ItemId {
	constexpr const char *battery = "battery", *battery2 = "battery2", *battery3 = "battery3";
	constexpr const char *battery4 = "battery4"; // 冷氣遙控器背面電池座裡拿出來的電池（使用者 2026-12-18 要求）
	inline bool is_battery(const std::string &id) { return id == battery || id == battery2 || id == battery3 || id == battery4; }
	constexpr const char *door_key = "door_key"; // 隔間門（第 3 面）的鑰匙
	constexpr const char *cabinet_key = "cabinet_key"; // 第 5 面櫃子的鑰匙
	constexpr const char *usb_gray = "usb_gray"; // 灰色 USB（用途還沒定）
	constexpr const char *scissors = "scissors"; // 第 7 面書桌右邊抽屜裡的剪刀（使用者 2026-12-18 要求）：拿去點第 4 面的泰迪熊，剪開後掉出藍色 USB
	constexpr const char *black_cube = "black_cube"; // 魔方陣 B 格裡的純黑方塊（使用者 2026-12-18 要求，沒有名稱、用途還沒定）
	constexpr const char *hand_mirror = "hand_mirror"; // 第二關的長方形鏡子（使用者 2026-12-18 草圖 IMG_0217，先放開局物品欄，用途還沒定）
	constexpr const char *ac_remote = "ac_remote"; // 冷氣遙控器（使用者 2026-12-18 要求，用途還沒定）
	constexpr const char *tri_mirror1 = "tri_mirror1", *tri_mirror2 = "tri_mirror2", *key_card = "key_card"; // 兩個三角鏡
	constexpr const char *color_poster = "color_poster";
	constexpr const char *keypad = "keypad_item"; // 數字鍵盤（隔間二東南角層架下面數來第二層，撿起來插到電腦上）
	constexpr const char *element_card = "element_card"; // 綠色抽屜裡的卡片（6 火、4 水、3 風） // 隔間門背面撕下來的三原色海報
}

/**
 * @brief 雷射路徑上的一點（房間座標）：t = 深度（0 正面牆、1 畫面邊緣），u = 左右（0 左牆、1 右牆）。高度用 LaserPattern::h。
 */
struct LaserPoint { double t, u; };

/**
 * @brief 往玩家這邊（或從玩家這邊往牆）射的光束，照使用者畫的樣子直接畫在畫面上：上窄下寬的梯形，接一個圓（光束打到玩家這邊的截面）。
 * 座標都用正面牆的比例（x：0 左緣、1 右緣；y：0 上緣、1 下緣；粗細和半徑用正面牆寬的比例）。
 */
struct LaserCone { double x1, y1, half1, x2, y2, r; };

/**
 * @brief 一種雷射的樣子（pattern）：每個視角各自寫好要畫的折線，不用計算鏡面反射。
 * @details 機關的狀態改變時（例如鏡子轉了方向），雷射路徑不同就是另一個 pattern：
 * 用 ViewManager::add_laser_pattern() 登記好，再用 set_laser() 開關（可以同時開好幾個，例如不同顏色）。
 */
struct LaserPattern
{
	ALLEGRO_COLOR color;   // 光束顏色
	double h = 0;          // 光束高度（0 地板、1 天花板），一般是魔方雷射口的高度
	double width = 22;     // 光束在正面牆上的粗細（像素），越靠近玩家畫得越粗
	// 視角 id → 這個視角裡看得到的折線（可以有好幾段）
	std::map<std::string, std::vector<std::vector<LaserPoint>>> paths;
	void add_path(const std::string &view_id, const std::vector<LaserPoint> &pts) { paths[view_id].push_back(pts); }
	// 視角 id → 這個視角裡朝玩家方向的光束（見 LaserCone）
	std::map<std::string, std::vector<LaserCone>> cones;
	void add_cone(const std::string &view_id, const LaserCone &c) { cones[view_id].push_back(c); }
	// 視角 id → 直接畫在畫面上的光束折線（點用正面牆的比例，同 LaserCone；half = 半寬，用正面牆寬的比例）。
	// 用在照使用者畫的樣子畫、不照透視算的光束；轉角畫成圓的
	// halves 不是空的話是每個點各自的半寬（朝玩家射的光束越近越粗）
	struct Strip { std::vector<std::pair<double, double>> pts; double half; std::vector<double> halves; };
	std::map<std::string, std::vector<Strip>> strips;
	// 在這些視角裡畫在其他雷射的下面（例如第 5 面 red_2 要被綠色蓋住，使用者 2026-12-17）
	std::set<std::string> under_views;
	void add_strip(const std::string &view_id, const std::vector<std::pair<double, double>> &pts, double half,
		const std::vector<double> &halves = {}) { strips[view_id].push_back({pts, half, halves}); }
};

/**
 * @brief 管理所有視角：目前在看哪個視角、處理點擊、畫出畫面。
 * @details 用法：Game 在 ROOM 狀態時每一幀呼叫 update() 和 draw()。
 * 所有房間的視角內容寫在 RoomSetup.cpp 的 build_room_views()。
 * 畫面右側是右側欄：MENU 按鈕、遊戲時間、物品欄（inventory）：點一下道具＝拿在手上，再點同一個＝打開道具特寫，
 * 拿著道具點另一個道具＝組合，拿著道具點場景的熱點＝對它使用（Hotspot::on_use），按右鍵放下。
 * 拿著道具點有特寫的熱點：先打開特寫，要在特寫裡再點一次才會使用（Closeup::on_use）；點到不能用的地方顯示 "Nothing happens."。
 * 按 F1 可以開關除錯模式：顯示所有熱點的框框和滑鼠座標，方便對照背景圖調整熱點位置。
 */
class ViewManager
{
public:
	~ViewManager();
	void init();
	void update();
	void draw();

	void add_view(const View &view);
	View *get_view(const std::string &id);
	void go_to(const std::string &id);
	const std::string &current_id() const { return current; }
	// 在主要視角按 Esc 會設成 true，Game 看到就結束遊戲
	bool quit_requested = false;
	bool escape_requested = false; // 打開出口門之後再點門：逃脫成功（使用者 2026-12-18 要求）
	static constexpr int time_limit_sec = 70 * 60; // 70 分鐘倒數計時（使用者 2026-12-20 要求，原本 30 分鐘）
	// 還剩幾秒（不會小於 0）；時間到的時候 Game 會切到失敗畫面
	int seconds_left() const;
	// 按了右側欄的 MENU 按鈕會設成 true，Game 看到就暫停（Game 要自己把它設回 false）
	bool menu_requested = false;
	// 場景的寬（視窗寬減掉右側欄），熱點座標要在 0 ~ scene_w 之間
	int scene_width() const { return scene_w; }
	const Rectangle &menu_button() const { return btn_menu; }
	// 主要視角正面那面牆在畫面上的範圍（微 3D 構圖），放牆上的東西時可以參考
	Rectangle front_wall() const;
	// 層架上魔術方塊、電池座在畫面上的範圍（當熱點的範圍用），left：在左邊還是右邊的層架
	Rectangle rubik_area(bool left) const;
	Rectangle battery_holder_area(bool left) const;
	// 層架最下層紅色 USB 在畫面上的範圍（撿起來的熱點用），left：在左邊還是右邊的層架
	Rectangle shelf_usb_area(bool left) const;
	Rectangle shelf_safe_area(bool left) const; // 層架下面數來第二層的密碼櫃（隔間一東北角）的點擊範圍
	Rectangle shelf_keypad_area(bool left) const; // 層架下面數來第二層的數字鍵盤（含線）的點擊範圍
	// 第二顆魔方的牆上電池座在畫面上的範圍：on_front = true 是掛在正面牆右邊（朝東看），false 是在左側牆上（朝南看）
	Rectangle wall_holder_area(bool on_front) const;
	// 正面牆上的門的範圍：x 從 x1 到 x2，下緣貼地板，高度是牆高的 2/3（不碰天花板）
	Rectangle front_door_area(double x1, double x2) const;
	// 側牆上靠近轉角的門（正面牆的門在轉角時，從隔壁視角看會出現在側牆上）
	Hotspot make_side_door(bool left, ALLEGRO_COLOR color, const std::string &target, double depth = -1) const; // depth < 0：整面側牆

	// 方便建立視角的小工具
	void add_main_views(const std::string &room, const std::string &room_title, ALLEGRO_COLOR color);
	void add_closeup(const std::string &id, const std::string &title, const std::string &parent, ALLEGRO_COLOR color);
	void add_hotspot(const std::string &view_id, const Hotspot &hotspot);
	void set_hotspot_enabled(const std::string &view_id, const std::string &hotspot_id, bool enabled);
	// 可以撿的道具：點了之後放進道具籃，熱點消失（熱點 id 就是道具 id）
	void add_pickup(const std::string &view_id, int x1, int y1, int x2, int y2, const std::string &item_id);
	// 可以撿的道具（見 Item.h）：登記道具資料，並在它 place() 過的每個視角加上撿起來的熱點（熱點 id 就是道具 id）
	void add_item(std::unique_ptr<PickupItem> item);
	// 遊戲進度旗標（名稱見 GameFlag），重新開始遊戲（init）時全部清掉
	void set_flag(const std::string &name, bool on = true) { if(on) flags.insert(name); else flags.erase(name); }
	bool flag(const std::string &name) const { return flags.count(name) > 0; }
	// 雷射：登記一種 pattern，再用 set_laser 打開／關掉（見 LaserPattern）
	void add_laser_pattern(const std::string &id, const LaserPattern &pattern) { lasers[id] = pattern; }
	void set_laser(const std::string &id, bool on);
	bool laser_on(const std::string &id) const { return active_lasers.count(id) > 0; }
	// 第一顆魔方雷射口（藍色面正中間）的位置（房間座標）：left = 在左邊的層架（朝東看）還是右邊（朝北看）
	LaserPoint rubik_hole(bool left) const;
	// 魔方某一面正中間的位置（房間座標，兩顆魔方的大小位置一樣）：left = 左邊層架還是右邊；front = 朝玩家的正面還是朝房間中間的內側面
	LaserPoint rubik_face_center(bool left, bool front) const;
	double rubik_hole_height() const;
	// 房間裡的一個點投影到畫面：t = 深度（0 在正面牆、1 在畫面邊緣），u = 左右（0 左牆、1 右牆），h = 高度（0 地板、1 天花板）
	Point room_point(double t, double u, double h) const;
	// 道具特寫：返回時回到打開特寫前的視角（parent 在打開時才決定）
	void add_item_closeup(const std::string &item_id, ALLEGRO_COLOR color);
	// 畫面下方顯示一行提示文字，幾秒後消失
	void show_message(const std::string &text);
	// 跳出式特寫（見 Closeup.h）：登記一個特寫，熱點的 zoom 設成這個 id 就能打開它
	void add_popup(const std::string &id, std::unique_ptr<Closeup> popup);
	void open_popup(const std::string &id);
	void close_popup() { Closeup *p = popup; popup = nullptr; if(p) p->on_close(); }
	bool popup_open() const { return popup != nullptr; } // 現在有沒有打開的特寫
	// 把 view_id 視角裡 zoom == group 的熱點放大畫進 panel 框裡（HotspotGroupCloseup 用）
	void draw_hotspot_group(const std::string &view_id, const std::string &group, const Rectangle &panel);
	// 放大特寫裡的一點（畫面座標）換回房間視角裡的座標，用來判斷點到放大圖裡的哪個東西
	Point hotspot_group_to_scene(const std::string &view_id, const std::string &group, const Rectangle &panel, const Point &m) const;

	Inventory inventory; // 工具區（道具籃）
private:
	void open_item_closeup(const std::string &item_id);
	void click_inventory_slot(int i);       // 點物品欄第 i 個道具（拿起、打開特寫、組合）
	std::vector<std::unique_ptr<PickupItem>> items; // add_item() 登記的道具
	std::set<std::string> flags;                    // 遊戲進度旗標
	std::map<std::string, LaserPattern> lasers;     // 登記的雷射 pattern
	std::set<std::string> active_lasers;            // 目前打開的雷射
	void draw_lasers(const View &v);
	// 放大特寫的縮放：群組範圍的中心 (cx, cy) 和倍率 s；群組裡沒有熱點就回傳 false
	bool hotspot_group_scale(const std::string &view_id, const std::string &group, const Rectangle &panel, double &cx, double &cy, double &s) const;
	void draw_hotspot(const View &v, const Hotspot &h, bool is_hover, bool skip_text = false); // skip_text：不畫格子上的字（放大特寫自己畫）
	std::map<std::string, std::unique_ptr<Closeup>> popups; // 所有登記的跳出式特寫
	Closeup *popup = nullptr; // 目前打開的特寫，nullptr 表示沒有打開
	void draw_sidebar();
	void draw_room_frame(const View &v, int W, int H);
	void side_wall_span(double x, double &top, double &bottom) const;
	// 層架上一個小箱子的 8 個角（畫面座標），a/b/高度的意思見 ViewManager.cpp 的 ShelfBox
	void shelf_box_corners(bool left, const ShelfBox &box, Point out[8]) const;
	void draw_shelf_items(bool left);
	// 牆上電池座的 4 個角（左上、右上、右下、左下，畫面座標）
	void wall_holder_corners(bool on_front, Point out[4]) const;
	void draw_wall_holder(bool on_front);
	int scene_w = 0;
	int play_frames = 0; // 遊戲時間（幀數）
	std::set<std::string> item_closeups; // 哪些 view 是道具特寫
	std::string message;
	int message_timer = 0;
	std::map<std::string, View> views;
	std::string current;
	bool debug_mode = false;
	ALLEGRO_FONT *big_font = nullptr; // 畫牆上大字用
	ALLEGRO_FONT *zoom_font = nullptr; // 放大特寫裡格子上的字
	int zoom_font_size = 0;
	// 固定在畫面上的按鈕位置
	Rectangle btn_left, btn_right, btn_back, btn_menu;
};

// 畫四邊形（p 是 4 個點的 x, y），thickness 0 表示不畫外框
void draw_quad(const std::vector<float> &p, ALLEGRO_COLOR fill, ALLEGRO_COLOR outline, float thickness);
// 畫一個面（四邊形 p0-p1-p2-p3），grid > 0 時畫 grid x grid 的分隔線（魔術方塊的小格子），thickness 是線的粗細
void draw_face(const Point &p0, const Point &p1, const Point &p2, const Point &p3, ALLEGRO_COLOR fill, ALLEGRO_COLOR edge, int grid, float thickness = 2);
// 單顆電池座正面的凹槽、上端彈簧、下端接點，畫在 (x1, y1) ~ (x2, y2) 這個正面裡（房間和特寫共用）
void draw_battery_slot(double x1, double y1, double x2, double y2);
// 放進電池座凹槽裡的電池（直立、正極朝上），範圍和 draw_battery_slot 一樣（房間和特寫共用）
void draw_battery_in_slot(double x1, double y1, double x2, double y2);

// 在 RoomSetup.cpp 裡定義所有房間的視角
void build_room_views(ViewManager &VM);

#endif
