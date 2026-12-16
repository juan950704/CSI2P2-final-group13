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

struct ALLEGRO_FONT;
struct ShelfBox; // 層架上的小箱子，定義在 ViewManager.cpp

/**
 * @brief 管理所有視角：目前在看哪個視角、處理點擊、畫出畫面。
 * @details 用法：Game 在 ROOM 狀態時每一幀呼叫 update() 和 draw()。
 * 所有房間的視角內容寫在 RoomSetup.cpp 的 build_room_views()。
 * 畫面右側是右側欄：MENU 按鈕、遊戲時間、物品欄（inventory）：點一下道具＝拿在手上，再點同一個＝打開道具特寫，
 * 拿著道具點另一個道具＝組合，拿著道具點場景的熱點＝對它使用（Hotspot::on_use），按右鍵放下。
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
	// 道具特寫：返回時回到打開特寫前的視角（parent 在打開時才決定）
	void add_item_closeup(const std::string &item_id, ALLEGRO_COLOR color);
	// 畫面下方顯示一行提示文字，幾秒後消失
	void show_message(const std::string &text);
	// 跳出式特寫（見 Closeup.h）：登記一個特寫，熱點的 zoom 設成這個 id 就能打開它
	void add_popup(const std::string &id, std::unique_ptr<Closeup> popup);
	void open_popup(const std::string &id);
	void close_popup() { popup = nullptr; }
	// 把 view_id 視角裡 zoom == group 的熱點放大畫進 panel 框裡（HotspotGroupCloseup 用）
	void draw_hotspot_group(const std::string &view_id, const std::string &group, const Rectangle &panel);
	// 放大特寫裡的一點（畫面座標）換回房間視角裡的座標，用來判斷點到放大圖裡的哪個東西
	Point hotspot_group_to_scene(const std::string &view_id, const std::string &group, const Rectangle &panel, const Point &m) const;

	Inventory inventory; // 工具區（道具籃）
private:
	void open_item_closeup(const std::string &item_id);
	// 放大特寫的縮放：群組範圍的中心 (cx, cy) 和倍率 s；群組裡沒有熱點就回傳 false
	bool hotspot_group_scale(const std::string &view_id, const std::string &group, const Rectangle &panel, double &cx, double &cy, double &s) const;
	void draw_hotspot(const View &v, const Hotspot &h, bool is_hover, bool skip_text = false); // skip_text：不畫格子上的字（放大特寫自己畫）
	std::map<std::string, std::unique_ptr<Closeup>> popups; // 所有登記的跳出式特寫
	Closeup *popup = nullptr; // 目前打開的特寫，nullptr 表示沒有打開
	void draw_sidebar();
	void draw_room_frame(const View &v, int W, int H);
	void side_wall_span(double x, double &top, double &bottom) const;
	// 房間裡的一個點投影到畫面：t = 深度（0 在正面牆、1 在畫面邊緣），u = 左右（0 左牆、1 右牆），h = 高度（0 地板、1 天花板）
	Point room_point(double t, double u, double h) const;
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

// 在 RoomSetup.cpp 裡定義所有房間的視角
void build_room_views(ViewManager &VM);

#endif
