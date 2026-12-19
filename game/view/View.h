#ifndef VIEW_H_INCLUDED
#define VIEW_H_INCLUDED

#include <string>
#include <vector>
#include <functional>
#include <allegro5/color.h>
#include "../shapes/Rectangle.h"

/**
 * @brief 畫面上一塊可以點擊的區域（熱點）。
 * @details 點擊後如果 target 不是空字串，就切換到 target 這個視角；
 * 如果有設定 on_click，也會呼叫它（解謎機關可以用這個）；撿道具用 ViewManager::add_pickup()。
 */
struct Hotspot
{
	Rectangle area;                   // 可點擊範圍（視窗座標）
	std::string label;                // 滑鼠移上去時顯示的名稱，空字串就不顯示任何字
	bool has_color = false;           // true：用 color 把整塊範圍塗滿（還沒有圖時用來畫門之類的東西）
	ALLEGRO_COLOR color;
	std::string text;                 // 沒有背景圖時，畫在熱點正中間的字（例如魔方陣的數字），空字串就不畫
	int grid = 0;                     // > 0 且 has_color：在範圍內畫 grid x grid 的分隔線（例如九宮格櫃子的門縫），內縮 grid_margin
	double grid_margin = 0;
	double depth = 0;                 // > 0 且 has_color：畫成立體的箱子（照使用者草圖的角度：看得到頂面和左右兩側），area 是正面，depth 是側面的寬（像素）
	bool rotated = false;             // true 且 has_color：畫成轉 45 度的立方體（看得到兩個側面和頂面），塞在 area 裡
	bool text_on_right = false;       // rotated 時 text 寫在右邊那面（false 寫在左邊那面）
	std::vector<float> shape;         // 有 4 個點（8 個數字）時，has_color 改畫成這個四邊形（例如側牆上的門）；點擊範圍還是 area
	std::string target;               // 點擊後要切換到的 view id，空字串表示不切換
	std::function<void()> on_click;   // 額外動作，可以不設定
	std::string id;                   // 熱點名稱，用 ViewManager::set_hotspot_enabled() 開關時要用，可以不設定
	// 跳出式特寫的名稱（見 Closeup.h）：不是空字串時，點這個熱點會打開用 ViewManager::add_popup() 登記的這個特寫，
	// 再點一下就關掉。好幾個熱點可以打開同一個特寫（例如第 1、2 面的魔術方塊和電池座都是 "rubik"）。
	// HotspotGroupCloseup 也用這個名稱當群組：同一個視角裡 zoom 一樣的熱點會一起被放大（例如數字板的 "magic"）。
	// 設了之後 on_click 和 target 不會觸發
	std::string zoom;
	// 有設定的話，熱點改成用這個函式自己畫（參數是 area），例如冷氣機、泰迪熊這種不是方塊的東西；滑鼠移上去一樣會畫框
	std::function<void(const Rectangle &area)> painter;
	bool invisible = false;         // true：熱點本身不畫任何東西（外觀已經由房間畫好，例如層架上的魔術方塊），只有滑鼠移上去或除錯模式才畫框
	bool enabled = true;              // false：不畫也不能點（例如道具撿走之後）
	// 手上拿著道具點這個熱點時呼叫，參數是道具 id；回傳 true 表示有用（道具會放下），false 會顯示 "Nothing happens."
	// 沒設定的話，拿著道具點擊就跟平常一樣
	std::function<bool(const std::string &item_id)> on_use;
};

/**
 * @brief 一個視角 = 一張背景圖 + 一些可以點擊的熱點。
 * @details 主要視角（main view）有左右箭頭可以轉向；
 * 特寫視角（close-up）沒有左右箭頭，只有返回按鈕，回到 parent。
 */
struct View
{
	std::string id;                   // 唯一名稱，例如 "R1_N"、"R1_N_box1"
	std::string title;                // 畫面左上角顯示的名稱
	std::string image_path;           // 背景圖路徑，空字串就畫佔位用的色塊
	std::string wallpaper_path;       // 主要視角：牆和天花板貼的壁紙（重複鋪滿、照透視縮放，地板改成淺紅地毯），空字串 = 沒貼
	// 主要視角：貼在正面牆上、不能點的裝飾（例如第 8 面的橢圓鏡），畫在壁紙上面、所有物件和熱點下面；參數是正面牆的範圍
	std::function<void(const Rectangle &front_wall)> wall_decor;
	std::string wall_text;            // 暫時用：沒有背景圖時，牆上正中間顯示的大字（例如編號）
	ALLEGRO_COLOR placeholder_color;  // 沒有背景圖時的底色
	bool is_closeup = false;
	std::string left, right;          // 主要視角：左右箭頭要轉到的 view id
	std::string parent;               // 特寫視角：返回按鈕要回到的 view id
	bool mirror_left = false;         // 主要視角：左邊角落有斜放的鏡子（沒背景圖時畫 #ECFFFF 鏡面）
	bool mirror_right = false;        // 主要視角：右邊角落有斜放的鏡子
	bool shelf_left = false;          // 主要視角：左邊角落有層架（沒背景圖時畫木頭色的層架）
	bool shelf_right = false;         // 主要視角：右邊角落有層架
	// 層架第二層（從上數）放著魔術方塊和電池座（機關）。同一個角落會出現在兩個視角，兩邊都要設。
	// 魔術方塊發射雷射的藍色面朝西：在右邊層架（朝北看東北角）時是朝房間中間的那面，在左邊層架（朝東看東北角）時是朝玩家的正面
	// 0 = 沒有，1 = 第一顆（隔間一東北角：藍色發射面＋層架上的電池座），2 = 第二顆（隔間二東南角：綠、紅兩面都有雷射口）
	int rubik_left = 0;
	int rubik_right = 0;
	// 第二顆魔方的電池座（兩格）掛在隔間二的東牆上、靠東南角：朝東看在正面牆右邊，朝南看在左側牆上
	bool wall_holder_front_right = false;
	bool wall_holder_side_left = false;
	// 層架最下層放著一個紅色 USB（使用者 2026-12-16 要求，隔間一東北角的層架，第 1、2 面都看得到）
	bool usb_left = false;
	bool usb_right = false;
	// 層架下面數來第二層放著數字鍵盤（有一條線），隔間二東南角的層架（第 6、7 面都看得到），撿走就不畫（使用者 2026-12-16 要求）
	bool keypad_left = false;
	bool keypad_right = false;
	// 層架下面數來第二層（紅色 USB 上面那層）放著密碼櫃（使用者 2026-12-18 要求，隔間一東北角的層架，第 1、2 面都看得到）
	bool safe_left = false;
	bool safe_right = false;
	std::vector<Hotspot> hotspots;
};

#endif
