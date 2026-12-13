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
 * 如果有設定 on_click，也會呼叫它（之後撿道具、解謎機關可以用這個）。
 */
struct Hotspot
{
	Rectangle area;                   // 可點擊範圍（視窗座標）
	std::string label;                // 滑鼠移上去時顯示的名稱，空字串就不顯示任何字
	bool has_color = false;           // true：用 color 把整塊範圍塗滿（還沒有圖時用來畫門之類的東西）
	ALLEGRO_COLOR color;
	std::string target;               // 點擊後要切換到的 view id，空字串表示不切換
	std::function<void()> on_click;   // 額外動作，可以不設定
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
	std::string wall_text;            // 暫時用：沒有背景圖時，牆上正中間顯示的大字（例如編號）
	ALLEGRO_COLOR placeholder_color;  // 沒有背景圖時的底色
	bool is_closeup = false;
	std::string left, right;          // 主要視角：左右箭頭要轉到的 view id
	std::string parent;               // 特寫視角：返回按鈕要回到的 view id
	std::vector<Hotspot> hotspots;
};

#endif
