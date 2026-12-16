#include "ViewManager.h"
#include "../data/DataCenter.h"
#include <memory>
#include <allegro5/allegro.h>
#include <allegro5/allegro_primitives.h>

/**
 * @file RoomSetup.cpp
 * @brief 所有房間的視角和熱點都在這裡設定。
 * @details
 * - 主要視角的 id 格式：<隔間>_<方位>，例如 R1_N（隔間一朝北）。
 * - 特寫視角的 id 格式：<所在視角>_<物件>，例如 R1_N_box1。
 * - 熱點座標是視窗座標，但右邊 220 是右側欄，場景範圍是 x 0 ~ 1060、y 0 ~ 720；正面牆的範圍用 VM.front_wall() 查。換上真正的背景圖後，按 F1 打開除錯模式，
 *   看滑鼠座標來調整每個熱點的範圍。
 * - 背景圖：設定 VM.get_view("R1_N")->image_path = "./assets/image/room/R1_N.png"; 即可，
 *   圖會自動縮放成整個視窗大小。
 *
 * 目前還沒放任何物件，每面牆只顯示一個編號 1 ~ 8，方便測試視角切換：
 *   隔間一：北 1、東 2、南 3、西 4
 *   隔間二：北 5、東 6、南 7、西 8
 *
 * 加物件的寫法（範例）：
 *   VM.add_closeup("R1_N_box1", "Box 1", "R1_N", closeup_color);
 *   VM.add_hotspot("R1_N", make_hotspot(300, 300, 500, 450, "Box 1", "R1_N_box1"));
 */

static Hotspot
make_hotspot(int x1, int y1, int x2, int y2, const std::string &label, const std::string &target) {
	Hotspot h;
	h.area = Rectangle(x1, y1, x2, y2);
	h.label = label;
	h.target = target;
	return h;
}

// 冷氣機底下的出風口是不是打開的（一開始關著，之後做機關時再打開）
static bool ac_vent_open = false;

/**
 * @brief 壁掛式分離式冷氣機（照使用者給的參考照片，沒有背景圖時的佔位畫法），塞在 a 這個範圍裡。
 * @details 冷氣掛得比眼睛高，所以除了白色的正面，還看得到底下那一面；出風口關著時導風板整片蓋住，打開時看得到裡面黑色的開口（ac_vent_open）。
 */
static void
draw_air_conditioner(const Rectangle &a) {
	const float x1 = a.x1, y1 = a.y1, x2 = a.x2, y2 = a.y2, h = y2 - y1;
	const float yb = y1 + h * 0.68f;                                  // 正面的下緣 = 底面的前緣
	const ALLEGRO_COLOR edge = al_map_rgb(175, 175, 172);
	// 底面（往牆裡縮一點的梯形，比正面暗）
	const std::vector<float> under = {x1 + 2, yb, x2 - 2, yb, x2 - 10, y2, x1 + 10, y2};
	draw_quad(under, al_map_rgb(222, 222, 219), edge, 2);
	const float vy1 = yb + 3, vy2 = y2 - 3;
	if(ac_vent_open) {
		// 出風口打開：底面裡的黑色開口，中間一片白色導風板、幾片直的小葉片
		const std::vector<float> vent = {x1 + 20, vy1, x2 - 26, vy1, x2 - 30, vy2, x1 + 24, vy2};
		draw_quad(vent, al_map_rgb(38, 38, 42), al_map_rgb(38, 38, 42), 0);
		for(int k = 1; k <= 7; ++k) {
			const float x = x1 + 22 + (x2 - x1 - 50) * k / 8.0f;
			al_draw_line(x, vy1 + 1, x + 1, vy2 - 1, al_map_rgb(85, 85, 90), 1.5f);
		}
		const float ly = (vy1 + vy2) / 2;
		al_draw_filled_rectangle(x1 + 24, ly - 2.5f, x2 - 30, ly + 2.5f, al_map_rgb(232, 232, 230));
	} else {
		// 出風口關著：導風板整片蓋住開口，只看得到一圈細細的縫
		const std::vector<float> flap = {x1 + 20, vy1, x2 - 26, vy1, x2 - 30, vy2, x1 + 24, vy2};
		draw_quad(flap, al_map_rgb(234, 234, 231), al_map_rgb(150, 150, 148), 1.5f);
	}
	// 右下角的小顯示窗
	al_draw_filled_rectangle(x2 - 22, yb + 3, x2 - 13, vy2 - 1, al_map_rgb(200, 200, 198));
	// 正面：圓角的白色面板，上面一條淺淺的面板接縫，左右兩端的側蓋
	al_draw_filled_rounded_rectangle(x1, y1, x2, yb, 9, 9, al_map_rgb(244, 244, 241));
	al_draw_rounded_rectangle(x1, y1, x2, yb, 9, 9, edge, 2);
	al_draw_line(x1 + 12, y1 + h * 0.13f, x2 - 12, y1 + h * 0.13f, al_map_rgb(222, 222, 219), 1.5f);
	al_draw_line(x1 + 8, y1 + 6, x1 + 8, yb - 4, al_map_rgb(225, 225, 222), 1.5f);
	al_draw_line(x2 - 8, y1 + 6, x2 - 8, yb - 4, al_map_rgb(225, 225, 222), 1.5f);
}

/**
 * @brief 坐著的泰迪熊（照使用者給的參考圖：粉米色、大頭、淺色嘴巴），塞在 a 這個範圍裡，屁股貼著 a 的下緣。
 */
static void
draw_teddy_bear(const Rectangle &a) {
	const float y1 = a.y1, w = a.x2 - a.x1, h = a.y2 - a.y1, cx = (a.x1 + a.x2) / 2;
	const ALLEGRO_COLOR fur = al_map_rgb(214, 180, 170), light = al_map_rgb(240, 222, 212);
	const ALLEGRO_COLOR inner = al_map_rgb(196, 150, 146), edge = al_map_rgb(150, 112, 104), dark = al_map_rgb(50, 32, 30);
	auto blob = [&](float x, float y, float rx, float ry, ALLEGRO_COLOR c) {
		al_draw_filled_ellipse(x, y, rx, ry, c);
		al_draw_ellipse(x, y, rx, ry, edge, 1.5f);
	};
	// 身體、肚子
	blob(cx, y1 + 0.72f * h, 0.29f * w, 0.21f * h, fur);
	al_draw_filled_ellipse(cx, y1 + 0.75f * h, 0.16f * w, 0.12f * h, light);
	// 往前伸的兩隻腳和腳掌
	for(int s = -1; s <= 1; s += 2) {
		blob(cx + s * 0.23f * w, y1 + 0.92f * h, 0.16f * w, 0.08f * h, fur);
		al_draw_filled_ellipse(cx + s * 0.29f * w, y1 + 0.92f * h, 0.065f * w, 0.055f * h, light);
	}
	// 抱在胸前的兩隻手
	for(int s = -1; s <= 1; s += 2) blob(cx + s * 0.20f * w, y1 + 0.67f * h, 0.10f * w, 0.12f * h, fur);
	// 耳朵（裡面粉一點）、大大的頭、淺色的嘴巴、鼻子、小眼睛
	for(int s = -1; s <= 1; s += 2) {
		blob(cx + s * 0.25f * w, y1 + 0.12f * h, 0.11f * w, 0.11f * w, fur);
		al_draw_filled_circle(cx + s * 0.25f * w, y1 + 0.12f * h, 0.06f * w, inner);
	}
	blob(cx, y1 + 0.33f * h, 0.31f * w, 0.25f * h, fur);
	blob(cx, y1 + 0.41f * h, 0.14f * w, 0.09f * h, light);
	al_draw_filled_ellipse(cx, y1 + 0.38f * h, 0.045f * w, 0.028f * h, dark);
	al_draw_line(cx, y1 + 0.40f * h, cx, y1 + 0.44f * h, dark, 1.5f);
	for(int s = -1; s <= 1; s += 2) al_draw_filled_circle(cx + s * 0.11f * w, y1 + 0.31f * h, 2.8f, dark);
}

/**
 * @brief 把房間裡的一個點投影到畫面（跟 ViewManager::room_point 一樣的算法，給這個檔案裡自己畫的立體物件用）。
 * @details t = 深度（0 貼正面牆、1 在畫面邊緣），u = 左右（0 左牆、1 右牆），h = 高度（0 地板、1 天花板，以那個深度的牆高算）
 */
struct RoomProjection
{
	float W, H, fx1, fy1, fx2, fy2; // 場景寬高、正面牆的範圍
	void at(double t, double u, double h, float &x, float &y) const {
		const double left = fx1 * (1 - t), right = fx2 + (W - fx2) * t;
		const double top = fy1 * (1 - t), bottom = fy2 + (H - fy2) * t;
		x = left + (right - left) * u;
		y = bottom - (bottom - top) * h;
	}
	// 房間裡一個水平的面（固定高度 h）：t 從 t1 到 t2、u 從 u1 到 u2 的四個角
	std::vector<float> floor_quad(double t1, double t2, double u1, double u2, double h) const {
		std::vector<float> p(8);
		at(t1, u1, h, p[0], p[1]); at(t1, u2, h, p[2], p[3]);
		at(t2, u2, h, p[4], p[5]); at(t2, u1, h, p[6], p[7]);
		return p;
	}
	// 房間裡一個面向玩家的直立面（固定深度 t）：u 從 u1 到 u2、h 從 h1 到 h2 的四個角
	std::vector<float> front_quad(double t, double u1, double u2, double h1, double h2) const {
		std::vector<float> p(8);
		at(t, u1, h2, p[0], p[1]); at(t, u2, h2, p[2], p[3]);
		at(t, u2, h1, p[4], p[5]); at(t, u1, h1, p[6], p[7]);
		return p;
	}
};

// 電腦桌的大小：桌面前緣的左右、離牆的深度、高度用 RoomProjection 的單位；頂面看起來的深度用像素，
// 跟第一關櫃子一樣稍微「從上面往下看」，才看得到桌面上的東西（照使用者給的參考圖）
static constexpr double desk_u1 = 0.18, desk_u2 = 0.44, desk_t2 = 0.45, desk_top = 0.3;
static constexpr double desk_top_depth = 44, desk_top_inset = 24; // 頂面：後緣比前緣高幾像素、左右各窄幾像素
static constexpr double desk_monitor_w = 140, desk_monitor_h = 84;  // 螢幕外框的大小（像素）；螢幕上緣不能碰到紅色的雷射高度線（使用者要求）

// 電腦桌頂面上的一點：a = 左到右（0 ~ 1），b = 後到前（0 ~ 1）。畫桌子和算綠色 USB 的點擊範圍都用這個
static void
desk_top_point(const RoomProjection &R, double a, double b, float &x, float &y) {
	float fx1, fy1, fx2, fy2;
	R.at(desk_t2, desk_u1, desk_top, fx1, fy1);
	R.at(desk_t2, desk_u2, desk_top, fx2, fy2);
	const float bx1 = fx1 + desk_top_inset, bx2 = fx2 - desk_top_inset, by = fy1 - desk_top_depth;
	const double l = bx1 + (fx1 - bx1) * b, r = bx2 + (fx2 - bx2) * b;
	x = l + (r - l) * a;
	y = by + (fy1 - by) * b;
}

// 桌上的綠色 USB 被撿走了沒（撿走後桌上就不畫它）
static bool green_usb_taken = false;
// 綠色 USB 在桌面上的範圍（a1 ~ a2 左右、b1 ~ b2 前後，含銀色接頭）
static constexpr double gusb_a1 = 0.60, gusb_a2 = 0.76, gusb_b1 = 0.22, gusb_b2 = 0.38;

/**
 * @brief 物品欄裡 USB 的圖示：彩色的頭 + 銀色的接頭（接頭朝右，頂面兩個方孔），斜放在格子中間。
 */
static void
draw_usb_icon(const Rectangle &r, ALLEGRO_COLOR head, ALLEGRO_COLOR head_dark) {
	const float cx = r.center_x(), cy = r.center_y(), s = (r.x2 - r.x1) / 80.0f; // 格子 80 像素時 s = 1
	ALLEGRO_TRANSFORM T, old;
	al_copy_transform(&old, al_get_current_transform());
	al_identity_transform(&T);
	al_rotate_transform(&T, -0.5f);
	al_scale_transform(&T, s, s);
	al_translate_transform(&T, cx, cy);
	al_compose_transform(&T, &old);
	al_use_transform(&T);
	const ALLEGRO_COLOR edge = al_map_rgb(70, 70, 75);
	// 銀色接頭（右邊）
	al_draw_filled_rectangle(4, -9, 26, 9, al_map_rgb(205, 205, 210));
	al_draw_rectangle(4, -9, 26, 9, edge, 1.5f);
	al_draw_filled_rectangle(9, -5, 14, -1, al_map_rgb(60, 60, 65));
	al_draw_filled_rectangle(18, -5, 23, -1, al_map_rgb(60, 60, 65));
	// 彩色的頭（左邊）
	al_draw_filled_rounded_rectangle(-26, -12, 6, 12, 4, 4, head);
	al_draw_rounded_rectangle(-26, -12, 6, 12, 4, 4, head_dark, 2);
	al_use_transform(&old);
}

/**
 * @brief 電腦桌（照使用者給的參考圖：木頭桌面、單支黑色桌腳、圓形底座，上面一台螢幕、鍵盤、滑鼠、綠色 USB）。
 * @details 桌子靠著正面牆、稍微偏左（位置看 desk_u1 / desk_u2）；螢幕是關著的（黑色，沒有畫面），鍵盤是數字鍵盤（都是使用者要求）。
 */
static void
draw_computer_desk(const RoomProjection &R) {
	const ALLEGRO_COLOR black = al_map_rgb(55, 55, 58), line = al_map_rgb(30, 30, 30);
	const ALLEGRO_COLOR wood_edge = al_map_rgb(150, 100, 55);
	// 桌面前緣的兩個角，往後（往上）推出頂面的後緣
	float fx1, fy1, fx2, fy2;
	R.at(desk_t2, desk_u1, desk_top, fx1, fy1);
	R.at(desk_t2, desk_u2, desk_top, fx2, fy2);
	const float bx1 = fx1 + desk_top_inset, bx2 = fx2 - desk_top_inset, by = fy1 - desk_top_depth;
	const float cx = (fx1 + fx2) / 2, thick = 9;
	// 頂面上的一點：a = 左到右（0 ~ 1），b = 後到前（0 ~ 1）
	auto on_top = [&](double a, double b, float &x, float &y) { desk_top_point(R, a, b, x, y); };
	auto top_quad = [&](double a1, double a2, double b1, double b2) {
		std::vector<float> p(8);
		on_top(a1, b1, p[0], p[1]); on_top(a2, b1, p[2], p[3]);
		on_top(a2, b2, p[4], p[5]); on_top(a1, b2, p[6], p[7]);
		return p;
	};

	// 圓形底座：地板上的橢圓，在桌面正中間的正下方
	float px, py_floor;
	R.at(desk_t2 * 0.55, 0.5, 0, px, py_floor);
	px = cx;
	al_draw_filled_ellipse(px, py_floor + 2, 40, 9, line);
	al_draw_filled_ellipse(px, py_floor, 40, 8, black);
	// 桌腳：從底座到桌面中間
	float tx, ty;
	on_top(0.5, 0.5, tx, ty);
	al_draw_filled_rectangle(px - 5, ty, px + 5, py_floor, black);
	al_draw_line(px - 3, ty, px - 3, py_floor, al_map_rgb(100, 100, 105), 2);

	// 桌面：頂面 + 正面的厚度
	draw_quad({bx1, by, bx2, by, fx2, fy2, fx1, fy1}, al_map_rgb(236, 176, 110), wood_edge, 2);
	draw_quad({fx1, fy1, fx2, fy2, fx2, fy2 + thick, fx1, fy1 + thick}, al_map_rgb(200, 140, 80), wood_edge, 2);

	// 螢幕：底座、支架、深灰色外框；螢幕是關著的（黑色，沒有畫面）
	float sx, sy;
	on_top(0.5, 0.22, sx, sy);
	al_draw_filled_ellipse(sx, sy, 25, 5, al_map_rgb(110, 110, 115));
	al_draw_ellipse(sx, sy, 25, 5, line, 1.5f);
	const float mw = desk_monitor_w, mh = desk_monitor_h;
	const float my2 = sy - 20, my1 = my2 - mh, mx1 = sx - mw / 2, mx2 = sx + mw / 2;
	al_draw_filled_rectangle(sx - 7, my2 - 4, sx + 7, sy, al_map_rgb(140, 140, 145));
	al_draw_rectangle(sx - 7, my2 - 4, sx + 7, sy, line, 1.5f);
	al_draw_filled_rounded_rectangle(mx1, my1, mx2, my2, 5, 5, al_map_rgb(75, 75, 80));
	al_draw_rounded_rectangle(mx1, my1, mx2, my2, 5, 5, line, 2.5f);
	al_draw_filled_rectangle(mx1 + 7, my1 + 7, mx2 - 7, my2 - 11, al_map_rgb(28, 28, 32));
	al_draw_rectangle(mx1 + 7, my1 + 7, mx2 - 7, my2 - 11, line, 1);
	// 螢幕右下角的綠色 USB（使用者說參考圖上的綠色東西是 USB）：平放在桌上，綠色的頭 + 銀色的接頭，接頭朝右
	// 比例照使用者的圖：頭短、只比接頭厚一點點，接頭不長但要夠厚（使用者說頭太大太厚、金屬太薄；接頭要加厚不是加長）
	auto front_strip = [&](double a1, double a2, double b, float th, ALLEGRO_COLOR c, ALLEGRO_COLOR e) {
		float ax, ay, bx, by2;
		on_top(a1, b, ax, ay);
		on_top(a2, b, bx, by2);
		draw_quad({ax, ay, bx, by2, bx, by2 + th, ax, ay + th}, c, e, 1);
	};
	if(!green_usb_taken) {
		draw_quad(top_quad(0.67, 0.76, 0.235, 0.365), al_map_rgb(205, 205, 210), al_map_rgb(70, 70, 75), 1);
		front_strip(0.67, 0.76, 0.365, 3.5f, al_map_rgb(160, 160, 165), al_map_rgb(70, 70, 75));
		draw_quad(top_quad(0.685, 0.71, 0.27, 0.33), al_map_rgb(60, 60, 65), al_map_rgb(60, 60, 65), 0);
		draw_quad(top_quad(0.725, 0.75, 0.27, 0.33), al_map_rgb(60, 60, 65), al_map_rgb(60, 60, 65), 0);
		draw_quad(top_quad(gusb_a1, 0.67, gusb_b1, gusb_b2), al_map_rgb(70, 200, 80), al_map_rgb(25, 105, 35), 1);
		front_strip(gusb_a1, 0.67, gusb_b2, 4, al_map_rgb(45, 150, 55), al_map_rgb(25, 105, 35));
	}

	// 數字鍵盤（照使用者給的參考圖）：黑色機身，上方一條空白和綠色指示燈，下面 4 欄 x 5 列黑色按鍵，
	// 右下角的 Enter 佔兩列高（Num Lock / * -、7 8 9 +、4 5 6 Back Space、1 2 3 Enter、0 000 .）
	const double ka1 = 0.37, ka2 = 0.53, kb1 = 0.44, kb2 = 0.98;
	draw_quad(top_quad(ka1, ka2, kb1, kb2), al_map_rgb(20, 20, 22), line, 1.5f);
	const double band = 0.14;                        // 上方空白（放指示燈）佔整個鍵盤長度的比例
	float lx, ly;
	on_top(ka1 + (ka2 - ka1) * 0.82, kb1 + (kb2 - kb1) * band * 0.5, lx, ly);
	al_draw_filled_circle(lx, ly, 1.3f, al_map_rgb(60, 220, 80));
	auto key = [&](int c, int r, int h) {           // 第 c 欄、第 r 列（0 在最上面），往下佔 h 列
		const double kb = kb1 + (kb2 - kb1) * band, cell_a = (ka2 - ka1) / 4, cell_b = (kb2 - kb) / 5;
		const double a1 = ka1 + cell_a * (c + 0.12), a2 = ka1 + cell_a * (c + 0.88);
		const double b1 = kb + cell_b * (r + 0.1), b2 = kb + cell_b * (r + h - 0.1);
		draw_quad(top_quad(a1, a2, b1, b2), al_map_rgb(48, 48, 52), al_map_rgb(85, 85, 90), 1);
	};
	for(int r = 0; r < 5; ++r)
		for(int c = 0; c < 4; ++c) {
			if(c == 3 && r == 4) continue;               // Enter 下半截
			key(c, r, (c == 3 && r == 3) ? 2 : 1);
		}
	// 滑鼠（參考圖沒有，使用者要求加的）：鍵盤右邊，黑色的橢圓，中間一條縫分出左右鍵
	float mcx, mcy;
	on_top(0.66, 0.66, mcx, mcy);
	al_draw_filled_ellipse(mcx, mcy + 2, 8, 6, line);
	al_draw_filled_ellipse(mcx, mcy, 7.5f, 5.5f, al_map_rgb(50, 50, 55));
	al_draw_line(mcx, mcy - 5.5f, mcx, mcy - 1, al_map_rgb(120, 120, 125), 1.2f);
	al_draw_filled_circle(mcx, mcy - 3, 1.2f, al_map_rgb(160, 160, 160));
}

// 紅色雷射高度線的高度（佔牆高）：層架從上數第二層木板 + 魔方高度的一半（同 ViewManager 的 rubik_box）
static constexpr double laser_height = 0.03 + (2.0 / 3.0 - 0.03) * 3 / 4 + 0.07 / 2;

// 書桌的大小：前緣的左右、離牆的深度、高度用 RoomProjection 的單位；頂面看起來的深度用像素
static constexpr double study_u1 = 0.36, study_u2 = 0.64, study_t2 = 0.35, study_top = 0.3;
static constexpr double study_top_depth = 40, study_top_inset = 22;

/**
 * @brief 書桌加上方牆上的兩片木色置物板（照使用者 2026-12-16 的草圖）。
 * @details 書桌：四支桌腳、看得到頂面、正面一排兩個抽屜（各一個小把手）。
 * 置物板：釘在牆上的兩片木板，下面那片的頂面在紅線正下方（不碰到紅線），上面那片在紅線上方。
 * 鏡子：書桌和下層置物板之間的牆上（草圖的藍框）。
 */
static void
draw_study_desk(const RoomProjection &R) {
	const ALLEGRO_COLOR wood = al_map_rgb(205, 150, 95), wood_top = al_map_rgb(222, 170, 112);
	const ALLEGRO_COLOR wood_dark = al_map_rgb(165, 115, 68), edge = al_map_rgb(120, 80, 45);
	const ALLEGRO_COLOR board = al_map_rgb(226, 190, 140), board_front = al_map_rgb(200, 160, 110);
	const ALLEGRO_COLOR board_edge = al_map_rgb(150, 110, 65);

	// ---- 牆上的兩片置物板 ----
	float wx1, wx2, wy, tmp;
	R.at(0, study_u1 + 0.02, laser_height, wx1, wy);
	R.at(0, study_u2 - 0.02, laser_height, wx2, tmp);
	auto shelf_board = [&](float back_y) {
		const float d = 16, thick = 8, out = 10; // 頂面看起來的深度、木板厚度、前緣比後緣往左右多出來的寬度
		draw_quad({wx1, back_y, wx2, back_y, wx2 + out, back_y + d, wx1 - out, back_y + d}, board, board_edge, 2);
		draw_quad({wx1 - out, back_y + d, wx2 + out, back_y + d, wx2 + out, back_y + d + thick, wx1 - out, back_y + d + thick},
			board_front, board_edge, 2);
	};
	shelf_board(wy + 6);    // 下面那片：頂面後緣在紅線正下方 6 像素
	shelf_board(wy - 92);   // 上面那片：在紅線上方

	// ---- 書桌 ----
	float fx1, fy, fx2;
	R.at(study_t2, study_u1, study_top, fx1, fy);
	R.at(study_t2, study_u2, study_top, fx2, tmp);
	const float bx1 = fx1 + study_top_inset, bx2 = fx2 - study_top_inset, by = fy - study_top_depth;
	const float thick = 8, apron = 30, leg = 10;
	// 書桌和下層置物板之間，牆上掛一面鏡子（草圖的藍框，#ECFFFF，外框和其他鏡子一樣）；下緣藏在桌面後面
	{
		const float mx1 = bx1 + 4, mx2 = bx2 - 4, my1 = wy + 6 + 16 + 8 + 6, my2 = by + 4;
		al_draw_filled_rectangle(mx1, my1, mx2, my2, al_map_rgb(0xEC, 0xFF, 0xFF));
		al_draw_rectangle(mx1, my1, mx2, my2, al_map_rgb(150, 190, 190), 4);
	}
	float floor_front, floor_back;
	R.at(study_t2, 0.5, 0, tmp, floor_front);
	R.at(0, 0.5, 0, tmp, floor_back);
	// 後面兩支桌腳（比較暗，被前面擋住一部分）
	al_draw_filled_rectangle(bx1 + 2, by, bx1 + 2 + leg * 0.8f, floor_back, wood_dark);
	al_draw_rectangle(bx1 + 2, by, bx1 + 2 + leg * 0.8f, floor_back, edge, 1.5f);
	al_draw_filled_rectangle(bx2 - 2 - leg * 0.8f, by, bx2 - 2, floor_back, wood_dark);
	al_draw_rectangle(bx2 - 2 - leg * 0.8f, by, bx2 - 2, floor_back, edge, 1.5f);
	// 頂面、桌面正面的厚度
	draw_quad({bx1, by, bx2, by, fx2, fy, fx1, fy}, wood_top, edge, 2);
	draw_quad({fx1, fy, fx2, fy, fx2, fy + thick, fx1, fy + thick}, wood, edge, 2);
	// 前面兩支桌腳
	al_draw_filled_rectangle(fx1 + 3, fy + thick, fx1 + 3 + leg, floor_front, wood);
	al_draw_rectangle(fx1 + 3, fy + thick, fx1 + 3 + leg, floor_front, edge, 2);
	al_draw_filled_rectangle(fx2 - 3 - leg, fy + thick, fx2 - 3, floor_front, wood);
	al_draw_rectangle(fx2 - 3 - leg, fy + thick, fx2 - 3, floor_front, edge, 2);
	// 桌面下的兩個抽屜，各有一個小把手
	const float ax1 = fx1 + 3 + leg, ax2 = fx2 - 3 - leg, ay1 = fy + thick, ay2 = ay1 + apron, mid = (ax1 + ax2) / 2;
	al_draw_filled_rectangle(ax1, ay1, ax2, ay2, wood);
	al_draw_rectangle(ax1, ay1, ax2, ay2, edge, 2);
	al_draw_line(mid, ay1, mid, ay2, edge, 2);
	for(int k = 0; k < 2; ++k) {
		const float cx = k == 0 ? (ax1 + mid) / 2 : (mid + ax2) / 2, cy = (ay1 + ay2) / 2;
		al_draw_filled_circle(cx, cy, 3.5f, al_map_rgb(70, 50, 35));
	}
}

/**
 * @brief 箱子（照使用者 2026-12-16 的草圖）：正面 = a，很薄（只露出一點頂面），
 * 材質像保險箱：深灰色的鋼板、內縮一圈的面板、四個角的鉚釘。
 */
static void
draw_box(const Rectangle &a) {
	const float x1 = a.x1, y1 = a.y1, x2 = a.x2, y2 = a.y2;
	const float d = 5, in = 3;  // 頂面看起來的高度、後緣左右各窄多少（使用者要求扁平一點：很薄的箱子）
	const ALLEGRO_COLOR edge = al_map_rgb(40, 42, 46);
	draw_quad({x1 + in, y1 - d, x2 - in, y1 - d, x2, y1, x1, y1}, al_map_rgb(140, 145, 152), edge, 1.5f);
	al_draw_filled_rectangle(x1, y1, x2, y2, al_map_rgb(92, 97, 105));
	al_draw_rectangle(x1, y1, x2, y2, edge, 2);
	// 內縮一圈的面板：上、左邊亮一點，下、右邊暗一點，看起來是壓出來的鋼板
	const float px1 = x1 + 8, py1 = y1 + 8, px2 = x2 - 8, py2 = y2 - 8;
	al_draw_filled_rectangle(px1, py1, px2, py2, al_map_rgb(105, 110, 118));
	al_draw_line(px1, py1, px2, py1, al_map_rgb(62, 66, 72), 2);
	al_draw_line(px1, py1, px1, py2, al_map_rgb(62, 66, 72), 2);
	al_draw_line(px1, py2, px2, py2, al_map_rgb(150, 155, 162), 2);
	al_draw_line(px2, py1, px2, py2, al_map_rgb(150, 155, 162), 2);
	// 四個角的鉚釘
	const float rx[2] = {x1 + 4, x2 - 4}, ry[2] = {y1 + 4, y2 - 4};
	for(float x : rx)
		for(float y : ry) {
			al_draw_filled_circle(x, y, 1.8f, al_map_rgb(170, 175, 182));
			al_draw_circle(x, y, 1.8f, edge, 0.8f);
		}
}

/**
 * @brief 上鎖的櫃子（照使用者 2026-12-16 的草圖，後來要求寬一點、自然一點）：正面 = a，
 * 上面看得到頂面（箱子就放在上面），兩扇門，右邊那扇靠中間有一個鎖孔，底下一條踢腳板。
 */
static void
draw_locked_cabinet(const Rectangle &a) {
	const float x1 = a.x1, y1 = a.y1, x2 = a.x2, y2 = a.y2;
	const float d = 12, in = 8;     // 頂面看起來的高度、後緣左右各窄多少
	const ALLEGRO_COLOR edge = al_map_rgb(85, 55, 30), body = al_map_rgb(150, 100, 60), door = al_map_rgb(165, 112, 70);
	draw_quad({x1 + in, y1 - d, x2 - in, y1 - d, x2, y1, x1, y1}, al_map_rgb(178, 124, 80), edge, 2);
	al_draw_filled_rectangle(x1, y1, x2, y2, body);
	al_draw_rectangle(x1, y1, x2, y2, edge, 2);
	// 兩扇門（內縮一圈，中間一條門縫）和底下的踢腳板
	const float dx1 = x1 + 7, dx2 = x2 - 7, dy1 = y1 + 7, dy2 = y2 - 14, mid = (x1 + x2) / 2;
	al_draw_filled_rectangle(dx1, dy1, mid - 1.5f, dy2, door);
	al_draw_rectangle(dx1, dy1, mid - 1.5f, dy2, edge, 1.5f);
	al_draw_filled_rectangle(mid + 1.5f, dy1, dx2, dy2, door);
	al_draw_rectangle(mid + 1.5f, dy1, dx2, dy2, edge, 1.5f);
	al_draw_line(x1 + 2, y2 - 7, x2 - 2, y2 - 7, edge, 1.5f);
	// 鎖孔：右邊那扇門靠中間、偏上，金色圓片上一個鑰匙孔（圓 + 下面的三角形）
	const float hx = mid + 12, hy = dy1 + (dy2 - dy1) * 0.25f;
	al_draw_filled_circle(hx, hy, 7, al_map_rgb(200, 170, 80));
	al_draw_circle(hx, hy, 7, al_map_rgb(120, 95, 30), 1.5f);
	al_draw_filled_circle(hx, hy - 1.5f, 2.2f, al_map_rgb(25, 20, 15));
	al_draw_filled_triangle(hx, hy - 1, hx - 2, hy + 4.5f, hx + 2, hy + 4.5f, al_map_rgb(25, 20, 15));
}

// 第 3 面抽屜櫃：三個抽屜（0 紅、1 藍、2 綠）打開了沒；拿對應顏色的 USB 點抽屜就會打開（使用者 2026-12-16 要求）
static bool drawer_open[3] = {false, false, false};
static const char *const drawer_usb[3] = {"usb_red", "usb_blue", "usb_green"}; // 每個抽屜要用的 USB（藍色 USB 還沒放進遊戲）

// 抽屜櫃正面 a 裡第 k 個抽屜的上下範圍（畫圖和判斷點到哪個抽屜共用）
static void
drawer_span(const Rectangle &a, int k, float &dy1, float &dy2) {
	const float top = a.y1 + 6, bottom = a.y2 - 12, h = (bottom - top) / 3;
	dy1 = top + h * k + 2;
	dy2 = top + h * (k + 1) - 2;
}

// 點 p 落在抽屜櫃 a 的第幾個抽屜，都沒有就回傳 -1
static int
drawer_at(const Rectangle &a, const Point &p) {
	if(p.x < a.x1 + 6 || p.x > a.x2 - 6) return -1;
	for(int k = 0; k < 3; ++k) {
		float dy1, dy2;
		drawer_span(a, k, dy1, dy2);
		if(p.y >= dy1 && p.y <= dy2) return k;
	}
	return -1;
}

/**
 * @brief 三層抽屜櫃（照使用者 2026-12-16 的草圖，第 3 面）：正面 = a，看得到頂面（箱子放在上面），
 * 三個抽屜由上到下是紅、藍、綠（草圖上三層分別塗了這三個顏色），每個抽屜左邊一個直的金屬把手，把手下面一個 USB 孔。
 */
static void
draw_drawer_cabinet(const Rectangle &a) {
	const float x1 = a.x1, y1 = a.y1, x2 = a.x2, y2 = a.y2;
	const float d = 12, in = 8;     // 頂面看起來的高度、後緣左右各窄多少（跟第 5 面的櫃子一樣）
	const ALLEGRO_COLOR edge = al_map_rgb(85, 55, 30);
	draw_quad({x1 + in, y1 - d, x2 - in, y1 - d, x2, y1, x1, y1}, al_map_rgb(178, 124, 80), edge, 2);
	al_draw_filled_rectangle(x1, y1, x2, y2, al_map_rgb(150, 100, 60));
	al_draw_rectangle(x1, y1, x2, y2, edge, 2);
	al_draw_line(x1 + 2, y2 - 7, x2 - 2, y2 - 7, edge, 1.5f); // 踢腳板
	const ALLEGRO_COLOR fronts[3] = {al_map_rgb(200, 75, 65), al_map_rgb(80, 135, 205), al_map_rgb(75, 155, 85)};
	for(int k = 0; k < 3; ++k) {
		float dy1, dy2;
		drawer_span(a, k, dy1, dy2);
		unsigned char r, g, b;
		al_unmap_rgb(fronts[k], &r, &g, &b);
		const ALLEGRO_COLOR dark = al_map_rgb(r * 6 / 10, g * 6 / 10, b * 6 / 10);
		const float fx1 = x1 + 6, fx2 = x2 - 6, fy1 = dy1, fy2 = dy2;
		if(drawer_open[k]) {
			// 打開的門（照使用者 2026-12-16 的開法草圖）：鉸鏈在右邊，門片往右、往玩家這邊轉開。
			// 原本的位置變成櫃子裡面（空的）：深色的洞、後面的木板和底板
			al_draw_filled_rectangle(fx1, fy1, fx2, fy2, al_map_rgb(30, 22, 15));
			const float bi = 12;                                                                       // 裡面往後縮的距離
			al_draw_filled_rectangle(fx1 + bi, fy1 + bi * 0.6f, fx2 - bi, fy2 - bi, al_map_rgb(120, 82, 50)); // 後面的木板
			draw_quad({fx1 + bi, fy2 - bi, fx2 - bi, fy2 - bi, fx2, fy2, fx1, fy2}, al_map_rgb(165, 115, 72), al_map_rgb(60, 40, 22), 1); // 底板
			draw_quad({fx1, fy1, fx1 + bi, fy1 + bi * 0.6f, fx1 + bi, fy2 - bi, fx1, fy2}, al_map_rgb(95, 62, 36), al_map_rgb(60, 40, 22), 1); // 左側板
			// 門片：鉸鏈邊（fx2）不動，另一邊轉到右邊、靠近玩家所以看起來比較高；看到的是門的正面（斜的、變窄）
			const float open_w = (fx2 - fx1) * 0.32f, grow = 5;
			const float ex = fx2 + open_w, ey1 = fy1 - grow, ey2 = fy2 + grow;                          // 門的另一邊（原本在左邊、有把手和 USB 孔的那邊）
			draw_quad({fx2, fy1, ex, ey1, ex, ey2, fx2, fy2}, fronts[k], dark, 1.5f);
			draw_quad({ex, ey1, ex + 3, ey1 + 1, ex + 3, ey2 - 1, ex, ey2}, dark, dark, 0);             // 門的厚度
			// 把手和插著的 USB 跟著門轉過去：都在門的外側邊附近，變得很窄
			const float hx2 = ex - open_w * 0.12f, hy2 = ey1 + (ey2 - ey1) * 0.38f;
			al_draw_filled_rounded_rectangle(hx2 - 1.5f, hy2 - 14, hx2 + 1.5f, hy2 + 14, 1, 1, al_map_rgb(200, 200, 205));
			al_draw_rounded_rectangle(hx2 - 1.5f, hy2 - 14, hx2 + 1.5f, hy2 + 14, 1, 1, al_map_rgb(90, 90, 95), 1);
			const float uy2 = ey2 - 7, uy1 = uy2 - 10;
			al_draw_filled_rectangle(hx2 - 4, uy1, hx2 + 4, uy2, al_map_rgb(150, 150, 155));             // USB 孔的外框
			al_draw_filled_rounded_rectangle(hx2 - 2, uy1 - 1, hx2 + 9, uy2 + 1, 2, 2, fronts[k]);       // 插著的 USB 頭，往門外突出
			al_draw_rounded_rectangle(hx2 - 2, uy1 - 1, hx2 + 9, uy2 + 1, 2, 2, dark, 1.2f);
			continue;
		}
		al_draw_filled_rectangle(fx1, fy1, fx2, fy2, fronts[k]);
		al_draw_rectangle(fx1, fy1, fx2, fy2, dark, 1.5f);
		// 把手：抽屜左邊一根直的金屬把手（偏上，下面留位置給 USB 孔）
		const float hx = fx1 + 14, hy = fy1 + (fy2 - fy1) * 0.38f;
		const float dy2_usb = fy2;
		al_draw_filled_rounded_rectangle(hx - 3, hy - 14, hx + 3, hy + 14, 2, 2, al_map_rgb(200, 200, 205));
		al_draw_rounded_rectangle(hx - 3, hy - 14, hx + 3, hy + 14, 2, 2, al_map_rgb(90, 90, 95), 1.2f);
		// USB 孔：把手正下方、抽屜左下角（照使用者 2026-12-16 的草圖），銀色外框、黑色洞、裡面一片舌片
		const float ux1 = hx - 10, ux2 = hx + 10, uy2 = dy2_usb - 6, uy1 = uy2 - 9;
		// 照使用者給的 USB 孔範例：灰色外框、深色的洞，上半部一片白色舌片
		al_draw_filled_rectangle(ux1 - 2, uy1 - 2, ux2 + 2, uy2 + 2, al_map_rgb(150, 150, 155));
		al_draw_filled_rectangle(ux1, uy1, ux2, uy2, al_map_rgb(35, 35, 38));
		al_draw_filled_rectangle(ux1 + 2, uy1 + 1.5f, ux2 - 2, uy1 + 5, al_map_rgb(235, 235, 238));
		al_draw_rectangle(ux1 - 2, uy1 - 2, ux2 + 2, uy2 + 2, al_map_rgb(80, 80, 85), 1);
	}
}

// 拿著 item 點第 k 個抽屜：顏色對了就打開抽屜，USB 插在抽屜上（從物品欄拿掉），回傳 true；不對回傳 false
static bool
try_open_drawer(ViewManager &VM, int k, const std::string &item) {
	if(k < 0 || drawer_open[k] || item != drawer_usb[k]) return false;
	drawer_open[k] = true;
	VM.inventory.remove(item);
	VM.show_message("The door opened.");
	return true;
}

/**
 * @brief 第 3 面抽屜櫃的特寫：放大畫房間裡的抽屜櫃（跟數字板一樣），
 * 手上拿著 USB 點對應顏色的抽屜就會打開；點框外面關掉特寫。
 */
class DrawerCloseup : public HotspotGroupCloseup
{
public:
	DrawerCloseup(ViewManager &vm, const Rectangle &cabinet)
		: HotspotGroupCloseup(vm, "R1_S", "drawers"), vm(vm), cabinet(cabinet) {}
	bool on_click(const Point &m) override {
		if(!m.overlap(panel())) return true;
		const std::string held = vm.inventory.selected_id();
		if(held.empty()) return false;
		const int k = drawer_at(cabinet, vm.hotspot_group_to_scene("R1_S", "drawers", panel(), m));
		if(try_open_drawer(vm, k, held)) vm.inventory.selected = -1;
		else vm.show_message("Nothing happens.");
		return false;
	}
private:
	ViewManager &vm;
	Rectangle cabinet;
};

void
build_room_views(ViewManager &VM) {
	const ALLEGRO_COLOR room1 = al_map_rgb(255, 255, 255); // 隔間一：白色
	const ALLEGRO_COLOR room2 = al_map_rgb(255, 255, 255); // 隔間二：白色

	// 道具：紅色 USB（隔間一東北角層架最下層）、綠色 USB（隔間二電腦桌上），點了就撿進物品欄（使用者 2026-12-16 要求）
	green_usb_taken = false;
	for(bool &o : drawer_open) o = false;
	{
		ItemInfo red;
		red.id = "usb_red"; red.name = "Red USB"; red.color = al_map_rgb(215, 40, 45);
		red.icon = [](const Rectangle &r) { draw_usb_icon(r, al_map_rgb(235, 50, 55), al_map_rgb(120, 20, 25)); };
		VM.inventory.define_item(red);
		ItemInfo green;
		green.id = "usb_green"; green.name = "Green USB"; green.color = al_map_rgb(45, 150, 55);
		green.icon = [](const Rectangle &r) { draw_usb_icon(r, al_map_rgb(70, 200, 80), al_map_rgb(25, 105, 35)); };
		VM.inventory.define_item(green);
	}

	VM.add_main_views("R1", "Room 1", room1);
	VM.add_main_views("R2", "Room 2", room2);

	// 牆上的編號
	const char *ids[8] = {"R1_N", "R1_E", "R1_S", "R1_W", "R2_N", "R2_E", "R2_S", "R2_W"};
	for(int i = 0; i < 8; ++i)
		VM.get_view(ids[i])->wall_text = std::to_string(i + 1);

	// 方位（使用者的平面圖）：隔間一在右、隔間二在左，兩個隔間共用的中間那道牆 = 隔間一的南牆(3) = 隔間二的北牆(5)。
	// 兩扇門：
	//   1. 隔間門：在中間那道牆的東端，兩面各畫一扇
	//      隔間一那面淡咖啡色 #C8A27A：朝南(3)正面牆最左邊；朝東(2)時在右邊側牆
	//      隔間二那面 #ECFFFF：朝北(5)正面牆最右邊；朝東(6)時在左邊側牆
	//   2. 出口門（偽裝成鏡子，#ECFFFF）：隔間一西牆(4)的南端 -> 朝西(4)正面牆最左邊；朝南(3)時在右邊側牆
	const ALLEGRO_COLOR mirror_color = al_map_rgb(0xEC, 0xFF, 0xFF); // #ECFFFF，和鏡子同色
	const ALLEGRO_COLOR door1_color = al_map_rgb(0xC8, 0xA2, 0x7A);  // 淡咖啡色 #C8A27A
	Hotspot door1 = make_hotspot(0, 0, 0, 0, "", "R2_N");
	door1.area = VM.front_door_area(85, 245); // 高度是牆高的 2/3
	door1.has_color = true;
	door1.color = door1_color;
	VM.add_hotspot("R1_S", door1);
	VM.add_hotspot("R1_E", VM.make_side_door(false, door1_color, "R2_N"));
	Hotspot door2 = make_hotspot(0, 0, 0, 0, "", "R1_S");
	door2.area = VM.front_door_area(815, 975); // 高度是牆高的 2/3
	door2.has_color = true;
	door2.color = mirror_color;
	VM.add_hotspot("R2_N", door2);
	VM.add_hotspot("R2_E", VM.make_side_door(true, mirror_color, "R1_S"));

	// 出口門：還沒做開門的條件，先鎖著
	Hotspot exit_door = make_hotspot(0, 0, 0, 0, "", "");
	exit_door.area = VM.front_door_area(85, 245); // 高度是牆高的 2/3
	exit_door.has_color = true;
	exit_door.color = mirror_color;
	exit_door.on_click = [&VM]() { VM.show_message("It's locked."); };
	VM.add_hotspot("R1_W", exit_door);
	Hotspot exit_side = VM.make_side_door(false, mirror_color, "");
	exit_side.on_click = exit_door.on_click;
	VM.add_hotspot("R1_S", exit_side);

	// 第 4 面牆（R1_W）：牆的上方中間掛一台冷氣機，冷氣機正下方的地板上坐著一隻泰迪熊
	{
		const Rectangle f = VM.front_wall();
		const double cx = (f.x1 + f.x2) / 2;
		Hotspot ac = make_hotspot(0, 0, 0, 0, "", "");
		ac.area = Rectangle(cx - 125, f.y1 + 10, cx + 125, f.y1 + 80); // 下面要留空間給牆上的編號「4」
		ac.painter = draw_air_conditioner;
		ac.id = "air_conditioner";
		VM.add_hotspot("R1_W", ac);
		Hotspot bear = make_hotspot(0, 0, 0, 0, "", "");
		bear.area = Rectangle(cx - 55, f.y2 - 130, cx + 55, f.y2);
		bear.painter = draw_teddy_bear;
		bear.id = "teddy_bear";
		VM.add_hotspot("R1_W", bear);
	}

	// 第 8 面牆（R2_W）：靠牆、稍微偏左放一張電腦桌（照使用者給的參考圖，另外加一個滑鼠）
	{
		const Rectangle f = VM.front_wall();
		RoomProjection R;
		R.W = VM.scene_width();
		R.H = f.y1 / 0.0625; // front_wall() 的上緣在畫面 6.25% 高
		R.fx1 = f.x1; R.fy1 = f.y1; R.fx2 = f.x2; R.fy2 = f.y2;
		float x1, y1, x2, y2, tmp;
		R.at(desk_t2, desk_u1, desk_top, x1, y1);                            // 桌面前緣的左邊
		R.at(desk_t2, desk_u2, desk_top, x2, tmp);                           // 桌面前緣的右邊
		y1 -= desk_top_depth + 7 + 20 + desk_monitor_h;                      // 往上到螢幕上緣
		R.at(desk_t2 * 0.55, 0.5, 0, tmp, y2);                               // 往下到底座
		y2 += 20;
		Hotspot desk = make_hotspot(0, 0, 0, 0, "", "");
		desk.area = Rectangle(x1, y1, x2, y2);
		desk.painter = [R](const Rectangle &) { draw_computer_desk(R); };
		desk.id = "computer_desk";
		VM.add_hotspot("R2_W", desk);
		// 桌上的綠色 USB：點了撿進物品欄，桌上就不畫它
		float ux1, uy1, ux2, uy2;
		desk_top_point(R, gusb_a1, gusb_b1, ux1, uy1);
		desk_top_point(R, gusb_a2, gusb_b2, ux2, uy2);
		Hotspot gusb = make_hotspot(0, 0, 0, 0, "Green USB", "");
		gusb.area = Rectangle(ux1 - 6, uy1 - 6, ux2 + 6, uy2 + 4 + 6);
		gusb.invisible = true; // 外觀由電腦桌畫好了
		gusb.id = "usb_green";
		gusb.on_click = [&VM]() {
			VM.inventory.add("usb_green");
			green_usb_taken = true;
			VM.set_hotspot_enabled("R2_W", "usb_green", false);
			VM.show_message("Got: Green USB");
		};
		VM.add_hotspot("R2_W", gusb);
	}

	// 第 7 面牆（R2_S）：正中間一張書桌，書桌上方牆上一面鏡子，再上去兩片木色置物板，一片在紅線正下方、一片在紅線上方（照使用者草圖）
	{
		const Rectangle f = VM.front_wall();
		RoomProjection R;
		R.W = VM.scene_width();
		R.H = f.y1 / 0.0625;
		R.fx1 = f.x1; R.fy1 = f.y1; R.fx2 = f.x2; R.fy2 = f.y2;
		float x1, y1, x2, y2, tmp;
		R.at(study_t2, study_u1, 0, x1, y2);     // 左下：前面桌腳落地的地方
		R.at(study_t2, study_u2, 0, x2, tmp);
		R.at(0, 0.5, laser_height, tmp, y1);
		Hotspot desk = make_hotspot(0, 0, 0, 0, "", "");
		desk.area = Rectangle(x1 - 12, y1 - 100, x2 + 12, y2);
		desk.painter = [R](const Rectangle &) { draw_study_desk(R); };
		desk.id = "study_desk";
		VM.add_hotspot("R2_S", desk);
	}

	// 鏡子：斜放在角落。每個角落會出現在相鄰的兩個視角裡（例如西北角 = 朝北的左邊 = 朝西的右邊）
	auto mirror_at = [&VM](const std::string &room, const std::string &corner) {
		// corner：NW、NE、SE、SW
		if(corner == "NW") { VM.get_view(room + "_N")->mirror_left = true;  VM.get_view(room + "_W")->mirror_right = true; }
		if(corner == "NE") { VM.get_view(room + "_E")->mirror_left = true;  VM.get_view(room + "_N")->mirror_right = true; }
		if(corner == "SE") { VM.get_view(room + "_S")->mirror_left = true;  VM.get_view(room + "_E")->mirror_right = true; }
		if(corner == "SW") { VM.get_view(room + "_W")->mirror_left = true;  VM.get_view(room + "_S")->mirror_right = true; }
	};
	mirror_at("R1", "NW");
	mirror_at("R2", "NW");
	mirror_at("R2", "SW");

	// 層架：放在角落，對應的兩個視角都看得到（R1_N 右邊 = 東北角、R2_E 右邊 = 東南角）
	auto shelf_at = [&VM](const std::string &room, const std::string &corner) {
		if(corner == "NW") { VM.get_view(room + "_N")->shelf_left = true;  VM.get_view(room + "_W")->shelf_right = true; }
		if(corner == "NE") { VM.get_view(room + "_E")->shelf_left = true;  VM.get_view(room + "_N")->shelf_right = true; }
		if(corner == "SE") { VM.get_view(room + "_S")->shelf_left = true;  VM.get_view(room + "_E")->shelf_right = true; }
		if(corner == "SW") { VM.get_view(room + "_W")->shelf_left = true;  VM.get_view(room + "_S")->shelf_right = true; }
	};
	shelf_at("R1", "NE");
	shelf_at("R2", "SE");

	// 機關：第 1、2 面牆之間（隔間一東北角）層架的第二層，放著魔術方塊和旁邊的電池座（放一顆電池）
	// 東北角 = 朝北(R1_N)的右邊層架 = 朝東(R1_E)的左邊層架，兩個視角都要放熱點
	VM.get_view("R1_N")->rubik_right = 1;
	VM.get_view("R1_E")->rubik_left = 1;
	// 同一個層架（隔間一東北角）的最下層放一個紅色 USB（使用者 2026-12-16 要求）
	VM.get_view("R1_N")->usb_right = true;
	VM.get_view("R1_E")->usb_left = true;
	// 紅色 USB：第 1、2 面都看得到，兩邊都放熱點；撿走後兩邊都不畫、熱點都關掉
	for(int k = 0; k < 2; ++k) {
		const bool left = (k == 1);
		Hotspot usb = make_hotspot(0, 0, 0, 0, "Red USB", "");
		usb.area = VM.shelf_usb_area(left);
		usb.invisible = true; // 外觀由層架畫好了
		usb.id = "usb_red";
		usb.on_click = [&VM]() {
			VM.inventory.add("usb_red");
			VM.get_view("R1_N")->usb_right = false;
			VM.get_view("R1_E")->usb_left = false;
			VM.set_hotspot_enabled("R1_N", "usb_red", false);
			VM.set_hotspot_enabled("R1_E", "usb_red", false);
			VM.show_message("Got: Red USB");
		};
		VM.add_hotspot(left ? "R1_E" : "R1_N", usb);
	}
	for(int k = 0; k < 2; ++k) {
		const bool left = (k == 1);
		const std::string view = left ? "R1_E" : "R1_N";
		Hotspot cube = make_hotspot(0, 0, 0, 0, "", "");
		cube.area = VM.rubik_area(left);
		cube.invisible = true; // 外觀由層架畫好了
		cube.id = "rubik_cube";
		cube.zoom = "rubik";
		VM.add_hotspot(view, cube);
		Hotspot holder = make_hotspot(0, 0, 0, 0, "", "");
		holder.area = VM.battery_holder_area(left);
		holder.invisible = true;
		holder.id = "battery_holder";
		holder.zoom = "rubik";
		VM.add_hotspot(view, holder);
	}

	// 小正方形鏡子：掛在正面牆上，中心在正中間的垂直線和紅色雷射高度線（魔方雷射口的高度）交叉的地方，邊長 72（2026-12-16 使用者要求從灰線改成紅線）
	// center_square()：算出這個位置（第一關魔方陣的中間格也用同一個位置和大小）
	const double square_half = 36; // 邊長 72
	auto center_square = [&VM, square_half]() {
		Rectangle f = VM.front_wall();
		const double wall_h = f.y2 - f.y1;
		const double h = laser_height;                               // 紅線的高度
		const double cx = (f.x1 + f.x2) / 2, cy = f.y2 - h * wall_h;
		return Rectangle(cx - square_half, cy - square_half, cx + square_half, cy + square_half);
	};
	auto square_mirror = [&VM, mirror_color, center_square](const std::string &view) {
		Hotspot m = make_hotspot(0, 0, 0, 0, "", "");
		m.area = center_square();
		m.has_color = true;
		m.color = mirror_color;
		VM.add_hotspot(view, m);
	};
	square_mirror("R1_S");

	// 第 3 面牆（R1_S）：跟第 5 面一樣，小正方形鏡子前面擋著保險箱材質的薄箱子，下面是三層抽屜櫃（用把手，沒有鎖）（照使用者草圖）
	{
		const Rectangle m = center_square();
		const Rectangle f = VM.front_wall();
		const double cx = (m.x1 + m.x2) / 2;
		Hotspot box = make_hotspot(0, 0, 0, 0, "", "");
		box.area = Rectangle(m.x1 - 3, m.y1 - 3, m.x2 + 3, m.y2 + 3);
		box.painter = draw_box;
		box.id = "mirror_box_3";
		Hotspot cab = make_hotspot(0, 0, 0, 0, "", "");
		cab.area = Rectangle(cx - 95, m.y2 + 3, cx + 95, f.y2 + 8);
		cab.painter = draw_drawer_cabinet;
		cab.id = "drawer_cabinet";
		cab.zoom = "drawers"; // 點了打開抽屜櫃的特寫（使用者 2026-12-16 要求）
		// 手上拿著 USB 直接點房間裡的抽屜也可以打開（看滑鼠點在哪個抽屜）
		const Rectangle cab_area = cab.area;
		cab.on_use = [&VM, cab_area](const std::string &item) {
			return try_open_drawer(VM, drawer_at(cab_area, DataCenter::get_instance()->mouse), item);
		};
		VM.add_hotspot("R1_S", cab);
		VM.add_popup("drawers", std::make_unique<DrawerCloseup>(VM, cab_area)); // 抽屜櫃的特寫
		VM.add_hotspot("R1_S", box);
	}
	square_mirror("R2_N");

	// 第 5 面牆（R2_N）：小正方形鏡子前面擋著一個保險箱材質的薄箱子（正面跟鏡子一樣大），箱子放在一個比它寬的上鎖櫃子上（照使用者草圖）
	{
		const Rectangle m = center_square();
		const Rectangle f = VM.front_wall();
		Hotspot box = make_hotspot(0, 0, 0, 0, "", "");
		box.area = Rectangle(m.x1 - 3, m.y1 - 3, m.x2 + 3, m.y2 + 3); // 比鏡子大一點點，把鏡子的外框也蓋住
		box.painter = draw_box;
		box.id = "mirror_box";
		Hotspot cab = make_hotspot(0, 0, 0, 0, "", "");
		const double cx = (m.x1 + m.x2) / 2;
		cab.area = Rectangle(cx - 95, m.y2 + 3, cx + 95, f.y2 + 8); // 比箱子寬（使用者要求自然一點），從箱子底下到地板
		cab.painter = draw_locked_cabinet;
		cab.id = "locked_cabinet";
		VM.add_hotspot("R2_N", cab);
		VM.add_hotspot("R2_N", box);
	}

	// 第一關：機關 1 的魔方陣，在第 1 面牆（R1_N）。一整個立體的薄櫃子（看得到頂面和兩側），正面用門縫分成 3x3 格；
	// 中間那格（5）的位置和大小跟第 3、5 面牆的小正方形鏡子一樣
	// 格子上的字還是 proposal 示意圖的暫定內容，等決定正確盤面再改
	{
		const char *cells[9] = {"4", "C", "2",
		                        "1", "5", "A",
		                        "8", "3", "B"};
		const double step = square_half * 2;                         // 每格邊長 72，格子之間只有門縫
		const double frame = 12;                                     // 櫃子外框的寬度
		const Rectangle mid = center_square();
		Hotspot cabinet = make_hotspot(0, 0, 0, 0, "", "");
		cabinet.area = Rectangle(mid.x1 - step - frame, mid.y1 - step - frame, mid.x2 + step + frame, mid.y2 + step + frame);
		cabinet.has_color = true;
		cabinet.color = al_map_rgb(200, 200, 205);                   // 金屬灰
		cabinet.grid = 3;
		cabinet.grid_margin = frame;
		cabinet.depth = 7;                                           // 薄櫃子：側面寬 7、頂面高約 10（照使用者草圖的角度）
		cabinet.id = "magic_cabinet";
		cabinet.zoom = "magic";                                     // 點櫃子（或上面的格子、方塊）打開特寫，再點一下關掉
		VM.add_hotspot("R1_N", cabinet);
		// 櫃子頂上的兩個紅色小方塊，寫著 "+" 和 "="：給玩家的提示（每一排加起來相等）
		// 轉 45 度斜放（不是正對玩家），字寫在朝櫃子中間的那一面
		auto hint_cube = [&VM, &cabinet](double cx, const std::string &text, bool text_on_right, const std::string &id) {
			const double w = 20, h = 21;                             // 方塊佔的範圍（小東西，擺在櫃子頂上）
			const double base = cabinet.area.y1 - cabinet.depth * 0.7;  // 下面的角放在櫃子頂面的中間
			Hotspot cube = make_hotspot(0, 0, 0, 0, "", "");
			cube.area = Rectangle(cx - w / 2, base - h, cx + w / 2, base);
			cube.has_color = true;
			cube.color = al_map_rgb(220, 70, 60);                    // 紅色
			cube.rotated = true;
			cube.text = text;
			cube.text_on_right = text_on_right;
			cube.id = id;
			cube.zoom = "magic";
			VM.add_hotspot("R1_N", cube);
		};
		hint_cube(cabinet.area.x1 + 50, "+", true, "magic_hint_plus");
		hint_cube(cabinet.area.x2 - 50, "=", false, "magic_hint_equal");
		// 九格各自是一個熱點（不另外上色，只顯示字），之後做互動用
		for(int r = 0; r < 3; ++r)
			for(int c = 0; c < 3; ++c) {
				Hotspot cell = make_hotspot(0, 0, 0, 0, "", "");
				const double dx = (c - 1) * step, dy = (r - 1) * step;
				cell.area = Rectangle(mid.x1 + dx, mid.y1 + dy, mid.x2 + dx, mid.y2 + dy);
				cell.text = cells[r * 3 + c];
				cell.id = "magic_" + std::to_string(r * 3 + c);
				cell.zoom = "magic";
				VM.add_hotspot("R1_N", cell);
			}
	}

	// 機關：第 6、7 面牆之間（隔間二東南角）層架的第四格（從下數，跟第一顆同一層），放第二顆魔方，
	// 雷射口和第一顆一樣高（對準紅色輔助線）。東南角 = 朝東(R2_E)的右邊層架 = 朝南(R2_S)的左邊層架
	// 它的電池座（兩格）掛在第 6 面（東牆）上、層架旁邊，有電線接到魔方
	VM.get_view("R2_E")->rubik_right = 2;
	VM.get_view("R2_S")->rubik_left = 2;
	VM.get_view("R2_E")->wall_holder_front_right = true;
	VM.get_view("R2_S")->wall_holder_side_left = true;
	for(int k = 0; k < 2; ++k) {
		const bool left = (k == 1);
		const std::string view = left ? "R2_S" : "R2_E";
		Hotspot cube2 = make_hotspot(0, 0, 0, 0, "", "");
		cube2.area = VM.rubik_area(left);
		cube2.invisible = true;
		cube2.id = "rubik_cube2";
		cube2.zoom = "rubik2";
		VM.add_hotspot(view, cube2);
		Hotspot holder2 = make_hotspot(0, 0, 0, 0, "", "");
		holder2.area = VM.wall_holder_area(!left);
		holder2.invisible = true;
		holder2.id = "battery_holder2";
		holder2.zoom = "rubik2";
		VM.add_hotspot(view, holder2);
	}

	// 跳出式特寫（見 Closeup.h）：熱點的 zoom 設成這裡的名字，點了就會打開
	//   magic：數字板，把 R1_N 裡 zoom == "magic" 的熱點（櫃子、九格、提示方塊）原樣放大
	//   rubik：魔術方塊和電池座，第 1、2 面不管點哪一個都打開這一張
	//   rubik2：第二顆魔方和牆上電池座，第 6、7 面不管點哪一個都打開這一張
	VM.add_popup("magic", std::make_unique<HotspotGroupCloseup>(VM, "R1_N", "magic"));
	VM.add_popup("rubik", std::make_unique<RubikCloseup>());
	VM.add_popup("rubik2", std::make_unique<Rubik2Closeup>());

	// 遊戲開始時看的方向
	VM.go_to("R1_N");
}
