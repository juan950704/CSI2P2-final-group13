#include "ViewManager.h"
#include "../data/DataCenter.h"
#include "../data/ImageCenter.h"
#include "../data/FontCenter.h"
#include "../Utils.h"
#include <allegro5/allegro_primitives.h>
#include <allegro5/allegro_font.h>
#include <allegro5/allegro_ttf.h>
#include <utility>
#include <vector>
#include <algorithm>
#include <cmath>

namespace ViewSetting {
	constexpr int arrow_size = 50;   // 返回按鈕的高
	constexpr int arrow_margin = 10; // 按鈕離視窗邊緣的距離
	constexpr int turn_diameter = 64; // 左右轉向圓形按鈕的直徑
	constexpr int sidebar_w = 220;    // 右側欄的寬度（選單按鈕、遊戲時間、物品欄）
}

// 滑鼠是否在 r 的內切圓裡（圓形按鈕用）
static bool
in_circle(const Point &m, const Rectangle &r) {
	double radius = (r.x2 - r.x1) / 2;
	return Point::dist2(m, Point(r.center_x(), r.center_y())) <= radius * radius;
}

ViewManager::~ViewManager() {
	if(big_font) al_destroy_font(big_font);
}

void
ViewManager::init() {
	if(!big_font) {
		big_font = al_load_ttf_font("./assets/font/Caviar_Dreams_Bold.ttf", 90, 0);
		GAME_ASSERT(big_font != nullptr, "cannot load big font for ViewManager.");
	}
	DataCenter *DC = DataCenter::get_instance();
	using namespace ViewSetting;
	const int H = DC->window_height;
	// 場景只畫在左邊，右邊 sidebar_w 是右側欄；以下的 W 指場景的寬
	scene_w = DC->window_width - sidebar_w;
	const int W = scene_w;
	// 左右轉向：圓形按鈕，放在場景最下方的左右兩角（Rectangle 只用來記錄外框）；返回：場景下方中間
	// 左右轉向的圓形按鈕放在右側欄最下面，左右並排
	const double sb_cx = W + sidebar_w / 2., by2 = H - 14, by1 = by2 - turn_diameter;
	btn_left = Rectangle(sb_cx - 14 - turn_diameter, by1, sb_cx - 14, by2);
	btn_right = Rectangle(sb_cx + 14, by1, sb_cx + 14 + turn_diameter, by2);
	btn_back = Rectangle(W / 2 - arrow_size * 2, H - arrow_margin - arrow_size, W / 2 + arrow_size * 2, H - arrow_margin);

	// 右側欄：最上面選單按鈕，下面遊戲時間，再下面「ITEMS」標題和物品欄
	btn_menu = Rectangle(W + 30, 15, W + sidebar_w - 30, 60);
	inventory.init(Rectangle(W + 10, 195, W + sidebar_w - 10, H - 14 - turn_diameter - 18));
	inventory.tooltip_x = W - 8;
	play_frames = 0;

	views.clear();
	build_room_views(*this);
	GAME_ASSERT(!current.empty(), "build_room_views() must call go_to() to set the starting view.");
}

void
ViewManager::add_view(const View &view) {
	GAME_ASSERT(views.count(view.id) == 0, "duplicated view id: %s", view.id.c_str());
	views[view.id] = view;
}

View *
ViewManager::get_view(const std::string &id) {
	auto it = views.find(id);
	return it == views.end() ? nullptr : &it->second;
}

void
ViewManager::go_to(const std::string &id) {
	GAME_ASSERT(get_view(id) != nullptr, "view not found: %s", id.c_str());
	debug_log("<ViewManager> %s -> %s\n", current.c_str(), id.c_str());
	current = id;
}

/**
 * @brief 建立一個隔間的四個主要視角：<room>_N、<room>_E、<room>_S、<room>_W。
 * @details 往左轉：N->W->S->E->N；往右轉：N->E->S->W->N。
 */
void
ViewManager::add_main_views(const std::string &room, const std::string &room_title, ALLEGRO_COLOR color) {
	static const char *dirs[4] = {"N", "E", "S", "W"};
	static const char *dir_names[4] = {"North", "East", "South", "West"};
	for(int i = 0; i < 4; ++i) {
		View v;
		v.id = room + "_" + dirs[i];
		v.title = room_title + " - " + dir_names[i];
		v.placeholder_color = color;
		v.is_closeup = false;
		v.right = room + "_" + dirs[(i + 1) % 4];
		v.left = room + "_" + dirs[(i + 3) % 4];
		add_view(v);
	}
}

void
ViewManager::add_closeup(const std::string &id, const std::string &title, const std::string &parent, ALLEGRO_COLOR color) {
	View v;
	v.id = id;
	v.title = title;
	v.placeholder_color = color;
	v.is_closeup = true;
	v.parent = parent;
	add_view(v);
}

void
ViewManager::add_hotspot(const std::string &view_id, const Hotspot &hotspot) {
	View *v = get_view(view_id);
	GAME_ASSERT(v != nullptr, "view not found: %s", view_id.c_str());
	v->hotspots.push_back(hotspot);
}

void
ViewManager::set_hotspot_enabled(const std::string &view_id, const std::string &hotspot_id, bool enabled) {
	View *v = get_view(view_id);
	GAME_ASSERT(v != nullptr, "view not found: %s", view_id.c_str());
	for(Hotspot &h : v->hotspots)
		if(h.id == hotspot_id) h.enabled = enabled;
}

void
ViewManager::add_pickup(const std::string &view_id, int x1, int y1, int x2, int y2, const std::string &item_id) {
	const ItemInfo *info = inventory.get_info(item_id);
	GAME_ASSERT(info != nullptr, "item not defined: %s", item_id.c_str());
	Hotspot h;
	h.area = Rectangle(x1, y1, x2, y2);
	h.label = info->name;
	h.id = item_id;
	h.on_click = [this, view_id, item_id]() {
		inventory.add(item_id);
		set_hotspot_enabled(view_id, item_id, false);
		show_message("Got: " + inventory.get_info(item_id)->name);
	};
	add_hotspot(view_id, h);
}

void
ViewManager::add_item_closeup(const std::string &item_id, ALLEGRO_COLOR color) {
	const ItemInfo *info = inventory.get_info(item_id);
	GAME_ASSERT(info != nullptr && !info->closeup.empty(), "item %s has no closeup id.", item_id.c_str());
	add_closeup(info->closeup, info->name, "", color);
	item_closeups.insert(info->closeup);
}

void
ViewManager::open_item_closeup(const std::string &item_id) {
	const ItemInfo *info = inventory.get_info(item_id);
	if(info->closeup.empty()) {
		show_message(info->name);
		return;
	}
	// 從另一個道具特寫打開時，返回要回到更早的那個視角，不要回到道具特寫
	std::string back_to = current;
	if(item_closeups.count(current)) back_to = get_view(current)->parent;
	View *cv = get_view(info->closeup);
	GAME_ASSERT(cv != nullptr, "item closeup view not found: %s", info->closeup.c_str());
	if(cv->id == current) return;
	cv->parent = back_to;
	go_to(cv->id);
}

void
ViewManager::show_message(const std::string &text) {
	message = text;
	message_timer = static_cast<int>(DataCenter::get_instance()->FPS * 2.5);
}

void
ViewManager::update() {
	DataCenter *DC = DataCenter::get_instance();
	if(DC->key_state[ALLEGRO_KEY_F1] && !DC->prev_key_state[ALLEGRO_KEY_F1])
		debug_mode = !debug_mode;
	if(message_timer > 0) --message_timer;
	++play_frames; // 只有在房間裡（沒暫停）才會呼叫 update()，所以暫停時不計時

	View *v = get_view(current);
	// 鍵盤也可以轉向／返回：左右方向鍵、下方向鍵或 Esc
	if(!v->is_closeup) {
		if(DC->key_state[ALLEGRO_KEY_LEFT] && !DC->prev_key_state[ALLEGRO_KEY_LEFT]) { go_to(v->left); return; }
		if(DC->key_state[ALLEGRO_KEY_RIGHT] && !DC->prev_key_state[ALLEGRO_KEY_RIGHT]) { go_to(v->right); return; }
		// 主要視角按 Esc：離開遊戲（特寫裡按 Esc 是返回）
		if(DC->key_state[ALLEGRO_KEY_ESCAPE] && !DC->prev_key_state[ALLEGRO_KEY_ESCAPE]) { quit_requested = true; return; }
	} else {
		bool back = (DC->key_state[ALLEGRO_KEY_DOWN] && !DC->prev_key_state[ALLEGRO_KEY_DOWN])
			|| (DC->key_state[ALLEGRO_KEY_ESCAPE] && !DC->prev_key_state[ALLEGRO_KEY_ESCAPE]);
		if(back) { go_to(v->parent); return; }
	}

	// 只處理「這一幀剛按下」的左鍵，避免切換後同一次點擊又觸發新畫面的熱點
	const Point &m = DC->mouse;
	// 右鍵：放下手上的道具
	if(DC->mouse_state[2] && !DC->prev_mouse_state[2]) inventory.selected = -1;
	if(!(DC->mouse_state[1] && !DC->prev_mouse_state[1])) return;

	// 右側欄：點到這裡就不會再點到場景
	if(m.x >= scene_w) {
		if(m.overlap(btn_menu)) { menu_requested = true; return; }
		if(!v->is_closeup) {
			if(in_circle(m, btn_left)) { go_to(v->left); return; }
			if(in_circle(m, btn_right)) { go_to(v->right); return; }
		}
		if(!inventory.contains(m)) return;
		if(inventory.on_scroll_up(m)) { inventory.scroll(-1); return; }
		if(inventory.on_scroll_down(m)) { inventory.scroll(1); return; }
		int i = inventory.item_at(m);
		if(i < 0) return;
		int sel = inventory.selected;
		if(sel < 0) {
			inventory.selected = i;                    // 拿起道具
		} else if(sel == i) {
			inventory.selected = -1;                   // 再點一次：打開道具特寫
			open_item_closeup(inventory.item(i));
		} else {
			std::string a = inventory.item(sel), b = inventory.item(i); // 拿著 a 點 b：組合
			inventory.selected = -1;
			if(!inventory.try_combine(a, b)) show_message("These can't be combined.");
		}
		return;
	}

	// 返回按鈕優先
	if(v->is_closeup && m.overlap(btn_back)) {
		go_to(v->parent);
		return;
	}

	// 熱點：後加入的畫在上面，所以從後面找
	for(auto it = v->hotspots.rbegin(); it != v->hotspots.rend(); ++it) {
		if(!it->enabled || !m.overlap(it->area)) continue;
		// 先複製一份，因為 on_click 或 go_to 之後 v 的內容可能被改變
		Hotspot h = *it;
		debug_log("<ViewManager> clicked hotspot: %s\n", h.label.c_str());
		// 手上拿著道具，而且這個熱點可以使用道具
		std::string held = inventory.selected_id();
		if(!held.empty() && h.on_use) {
			if(h.on_use(held)) inventory.selected = -1;
			else show_message("Nothing happens.");
			return;
		}
		if(h.on_click) h.on_click();
		if(!h.target.empty()) go_to(h.target);
		return;
	}
}

// 鏡子和門的高度：佔牆高的 2/3，下緣貼地板，不碰到天花板
static constexpr double object_ratio = 2.0 / 3.0;

/**
 * @brief 左邊側牆上某個 x 的位置，牆的上緣（天花板斜線）和下緣（地板斜線）的 y。右邊側牆用 scene_w - x 鏡像。
 */
void
ViewManager::side_wall_span(double x, double &top, double &bottom) const {
	const int H = DataCenter::get_instance()->window_height;
	Rectangle f = front_wall();
	double t = (f.x1 - x) / f.x1;   // 0：正面牆的邊；1：畫面邊緣
	top = f.y1 * (1 - t);
	bottom = f.y2 + (H - f.y2) * t;
}

/**
 * @brief 沒有背景圖時，畫出微 3D 的房間：正面的牆、兩側的牆、天花板和地板（單點透視），有鏡子的角落畫上鏡面（#ECFFFF）。
 * @details 正面牆的範圍是 front_wall()。
 */
void
ViewManager::draw_room_frame(const View &v, int W, int H) {
	const ALLEGRO_COLOR line = al_map_rgb(30, 30, 30);
	const ALLEGRO_COLOR side = al_map_rgb(225, 225, 225);    // 側牆稍微暗一點
	const ALLEGRO_COLOR floor = al_map_rgb(205, 205, 205);   // 地板再暗一點
	const ALLEGRO_COLOR ceiling = al_map_rgb(240, 240, 240); // 天花板
	Rectangle f = front_wall();
	// 側牆
	al_draw_filled_rectangle(0, 0, f.x1, H, side);
	al_draw_filled_rectangle(f.x2, 0, W, H, side);
	// 天花板、地板：梯形 = 兩個三角形
	draw_quad({0, 0, static_cast<float>(W), 0, static_cast<float>(f.x2), static_cast<float>(f.y1),
		static_cast<float>(f.x1), static_cast<float>(f.y1)}, ceiling, line, 0);
	draw_quad({static_cast<float>(f.x1), static_cast<float>(f.y2), static_cast<float>(f.x2), static_cast<float>(f.y2),
		static_cast<float>(W), static_cast<float>(H), 0, static_cast<float>(H)}, floor, line, 0);
	// 線條：正面牆的四邊、天花板和地板的四條斜線
	al_draw_rectangle(f.x1, f.y1, f.x2, f.y2, line, 4);
	al_draw_line(f.x1, f.y1, 0, 0, line, 4);
	al_draw_line(f.x2, f.y1, W, 0, line, 4);
	al_draw_line(f.x1, f.y2, 0, H, line, 4);
	al_draw_line(f.x2, f.y2, W, H, line, 4);

	// 房間裡的一個點：t = 深度（0 在正面牆、1 在畫面邊緣），u = 左右（0 左牆、1 右牆），h = 高度（0 地板、1 天花板）
	auto room_pt = [&](double t, double u, double h, std::vector<float> &out) {
		const double left = f.x1 * (1 - t), right = f.x2 + (W - f.x2) * t;
		const double top = f.y1 * (1 - t), bottom = f.y2 + (H - f.y2) * t;
		out.push_back(static_cast<float>(left + (right - left) * u));
		out.push_back(static_cast<float>(bottom - (bottom - top) * h));
	};
	// 角落鏡子和層架的大小：寬 sw（沿正面牆）、深 sd（沿側牆往玩家這邊），畫面上看起來底面是正方形
	const double corner_w = 0.09, corner_d = 0.5;
	// 鏡子：45 度斜放在角落，從正面牆上（離角落 corner_w）斜到側牆上（離角落 corner_d），大小和層架差不多；高度是牆高的 2/3，下緣貼地板
	auto draw_mirror = [&](bool left) {
		const double u_wall = left ? corner_w : 1 - corner_w; // 在正面牆上那一邊
		const double u_side = left ? 0 : 1;                   // 在側牆上那一邊
		std::vector<float> pts;
		room_pt(0, u_wall, object_ratio, pts);
		room_pt(corner_d, u_side, object_ratio, pts);
		room_pt(corner_d, u_side, 0, pts);
		room_pt(0, u_wall, 0, pts);
		draw_quad(pts, al_map_rgb(0xEC, 0xFF, 0xFF) /* #ECFFFF */, al_map_rgb(150, 190, 190), 4);
	};
	if(v.mirror_left) draw_mirror(true);
	if(v.mirror_right) draw_mirror(false);

	// 層架：靠在角落的鐵架（四根黑色柱子 + 5 層木板，中間是空的，看得到後面的牆）
	auto draw_shelf = [&](bool left) {
		const double sw = corner_w, sd = corner_d, sh = object_ratio; // 正面寬、深、高（和角落鏡子一樣大）
		const ALLEGRO_COLOR board = al_map_rgb(0xE6, 0xC8, 0x96);  // 木板顏色
		const ALLEGRO_COLOR metal = al_map_rgb(25, 25, 25);        // 鐵架黑色
		const double u_in = left ? sw : 1 - sw;  // 靠房間中間那一側
		const double u_out = left ? 0 : 1;       // 貼著側牆那一側
		auto pt = [&](double t, double u, double h) { std::vector<float> p; room_pt(t, u, h, p); return p; };
		auto post = [&](double t, double u, float thick) {
			std::vector<float> a = pt(t, u, 0), b = pt(t, u, sh);
			al_draw_line(a[0], a[1], b[0], b[1], metal, thick);
		};
		// 後面兩根柱子（貼著正面牆）
		post(0, u_in, 5); post(0, u_out, 5);
		// 5 層木板：從上往下畫，每層是一塊水平的四邊形，前緣和內側邊是黑色橫桿
		const int board_count = 5;
		for(int i = board_count - 1; i >= 0; --i) {
			const double h = 0.03 + (sh - 0.03) * i / (board_count - 1);
			std::vector<float> back_in = pt(0, u_in, h), back_out = pt(0, u_out, h);
			std::vector<float> front_in = pt(sd, u_in, h), front_out = pt(sd, u_out, h);
			draw_quad({ back_in[0], back_in[1], back_out[0], back_out[1], front_out[0], front_out[1], front_in[0], front_in[1] },
				board, metal, 0);
			al_draw_line(front_in[0], front_in[1], front_out[0], front_out[1], metal, 6);  // 前面的橫桿
			al_draw_line(back_in[0], back_in[1], front_in[0], front_in[1], metal, 4);     // 內側的橫桿
		}
		// 前面兩根柱子
		post(sd, u_in, 7); post(sd, u_out, 7);
	};
	if(v.shelf_left) draw_shelf(true);
	if(v.shelf_right) draw_shelf(false);

	// 【開發用，之後要刪掉】灰色參考線：層架 5 層木板高度的等高線（正面牆和兩側牆）＋正面牆正中間的垂直線，方便對齊其他物件
	{
		const ALLEGRO_COLOR guide = al_map_rgb(150, 150, 150);
		const double sh = object_ratio;
		for(int i = 0; i < 5; ++i) {
			const double h = 0.03 + (sh - 0.03) * i / 4; // 和 draw_shelf 的木板高度一樣
			std::vector<float> p;
			room_pt(1, 0, h, p); room_pt(0, 0, h, p); room_pt(0, 1, h, p); room_pt(1, 1, h, p);
			al_draw_line(p[0], p[1], p[2], p[3], guide, 2);  // 左側牆
			al_draw_line(p[2], p[3], p[4], p[5], guide, 2);  // 正面牆
			al_draw_line(p[4], p[5], p[6], p[7], guide, 2);  // 右側牆
		}
		// 正面牆正中間的垂直線
		const float cx = static_cast<float>((f.x1 + f.x2) / 2);
		al_draw_line(cx, static_cast<float>(f.y1), cx, static_cast<float>(f.y2), guide, 2);
	}
}

/**
 * @brief 畫四邊形（4 個點，順時針或逆時針都可以）：拆成兩個三角形來填色，再畫外框。
 */
void
draw_quad(const std::vector<float> &p, ALLEGRO_COLOR fill, ALLEGRO_COLOR outline, float thickness) {
	al_draw_filled_triangle(p[0], p[1], p[2], p[3], p[4], p[5], fill);
	al_draw_filled_triangle(p[0], p[1], p[4], p[5], p[6], p[7], fill);
	if(thickness > 0) al_draw_polygon(p.data(), 4, ALLEGRO_LINE_JOIN_ROUND, outline, thickness, 1);
}

/**
 * @brief 正面牆上的門：x 從 x1 到 x2，下緣貼地板，高度是牆高的 2/3。
 */
Rectangle
ViewManager::front_door_area(double x1, double x2) const {
	Rectangle f = front_wall();
	return Rectangle(x1, f.y2 - object_ratio * (f.y2 - f.y1), x2, f.y2);
}

/**
 * @brief 側牆上靠近轉角的門（從正面牆的門延伸過來，轉到隔壁視角時會在側牆上看到）。
 * @param left true：門在左邊側牆；false：右邊側牆
 * @param depth 門在側牆上佔的寬度（畫面上的像素），預設 -1 表示整面側牆
 */
Hotspot
ViewManager::make_side_door(bool left, ALLEGRO_COLOR color, const std::string &target, double depth) const {
	Rectangle f = front_wall();
	if(depth < 0 || depth > f.x1) depth = f.x1; // 預設：門佔滿整面側牆
	double far_x = f.x1, near_x = f.x1 - depth;
	double far_top, far_bottom, near_top, near_bottom;
	side_wall_span(far_x, far_top, far_bottom);
	side_wall_span(near_x, near_top, near_bottom);
	Hotspot h;
	h.has_color = true;
	h.color = color;
	h.target = target;
	h.shape = {
		static_cast<float>(far_x), static_cast<float>(far_bottom - object_ratio * (far_bottom - far_top)),
		static_cast<float>(near_x), static_cast<float>(near_bottom - object_ratio * (near_bottom - near_top)),
		static_cast<float>(near_x), static_cast<float>(near_bottom),
		static_cast<float>(far_x), static_cast<float>(far_bottom)
	};
	if(!left) for(int i = 0; i < 8; i += 2) h.shape[i] = scene_w - h.shape[i];
	h.area = Rectangle(std::min(h.shape[0], h.shape[2]), std::min(h.shape[1], h.shape[3]),
		std::max(h.shape[0], h.shape[2]), std::max(h.shape[5], h.shape[7]));
	return h;
}

Rectangle
ViewManager::front_wall() const {
	// 正面牆：左右各內縮 8%，上緣在畫面 6% 高（上面是天花板），下緣在 88.5% 高（下面是地板）
	DataCenter *DC = DataCenter::get_instance();
	const int H = DC->window_height;
	const double inset = scene_w * 0.08;
	return Rectangle(inset, H * 0.0625, scene_w - inset, H * 0.885);
}

/**
 * @brief 畫一個轉 45 度的立方體（例如第一關櫃子頂上的提示方塊），塞在 a 這個範圍裡。
 * @details 頂面是菱形，下面是左右兩個側面；text 寫在其中一個側面上，跟著那一面斜。
 */
static void
draw_rotated_cube(const Rectangle &a, ALLEGRO_COLOR color, ALLEGRO_COLOR edge, const std::string &text, bool text_on_right) {
	const float x1 = a.x1, x2 = a.x2, y1 = a.y1, y2 = a.y2;
	const float cx = (x1 + x2) / 2, t = (x2 - x1) * 0.25f; // t：菱形上下的高度的一半
	const float s = (y2 - y1) - 2 * t;                       // 側面的高度
	unsigned char r, g, b;
	al_unmap_rgb(color, &r, &g, &b);
	auto shade = [&](double k) {
		auto c = [&](unsigned char x) { return static_cast<unsigned char>(std::min(255.0, x * k)); };
		return al_map_rgb(c(r), c(g), c(b));
	};
	draw_quad({x1, y1 + t, cx, y1 + 2 * t, cx, y2, x1, y1 + t + s}, shade(0.9), edge, 2);    // 左側面
	draw_quad({cx, y1 + 2 * t, x2, y1 + t, x2, y1 + t + s, cx, y2}, shade(0.75), edge, 2);   // 右側面
	draw_quad({cx, y1, x2, y1 + t, cx, y1 + 2 * t, x1, y1 + t}, shade(1.15), edge, 2);       // 頂面
	if(text.empty()) return;
	// 字跟著側面斜：左側面往右下斜、右側面往右上斜
	// 方塊小的時候用小字
	ALLEGRO_FONT *font = FontCenter::get_instance()->caviar_dreams[(x2 - x1) < 40 ? FontSize::SMALL : FontSize::MEDIUM];
	const float fx = text_on_right ? (cx + x2) / 2 : (x1 + cx) / 2;
	const float fy = y1 + 1.5f * t + s / 2;
	ALLEGRO_TRANSFORM T;
	al_identity_transform(&T);
	al_scale_transform(&T, 0.75f, 1);
	al_vertical_shear_transform(&T, text_on_right ? -std::atan(0.5f) : std::atan(0.5f));
	al_translate_transform(&T, fx, fy);
	ALLEGRO_TRANSFORM old;
	al_copy_transform(&old, al_get_current_transform());
	al_compose_transform(&T, &old);
	al_use_transform(&T);
	al_draw_text(font, al_map_rgb(40, 20, 20), 0, -al_get_font_line_height(font) / 2.f, ALLEGRO_ALIGN_CENTRE, text.c_str());
	al_use_transform(&old);
}

static void
draw_arrow_button(const Rectangle &r, int dir, bool hover) {
	// dir: 0 = 左, 1 = 右, 2 = 下
	ALLEGRO_COLOR bg = hover ? al_map_rgb(230, 140, 0) : al_map_rgb(0xBE, 0xBE, 0xBE); // 平常 #BEBEBE，滑鼠移上去變橘色
	ALLEGRO_COLOR fg = al_map_rgb(255, 255, 255);
	float cx = r.center_x(), cy = r.center_y();
	if(dir == 2) al_draw_filled_rounded_rectangle(r.x1, r.y1, r.x2, r.y2, 8, 8, bg);
	else al_draw_filled_circle(cx, cy, (r.x2 - r.x1) / 2, bg); // 左右轉向是圓形
	float s = 14;
	if(dir == 0) al_draw_filled_triangle(cx - s, cy, cx + s * 0.7f, cy - s, cx + s * 0.7f, cy + s, fg);
	else if(dir == 1) al_draw_filled_triangle(cx + s, cy, cx - s * 0.7f, cy - s, cx - s * 0.7f, cy + s, fg);
	else al_draw_filled_triangle(cx, cy + s * 0.7f, cx - s, cy - s * 0.5f, cx + s, cy - s * 0.5f, fg);
}

void
ViewManager::draw() {
	DataCenter *DC = DataCenter::get_instance();
	ImageCenter *IC = ImageCenter::get_instance();
	FontCenter *FC = FontCenter::get_instance();
	const int W = scene_w, H = DC->window_height; // W：場景的寬（不含右側欄）
	View *v = get_view(current);
	const Point &m = DC->mouse;

	// 背景：有圖就縮放到整個場景，沒圖就畫色塊和視角名稱
	if(!v->image_path.empty()) {
		ALLEGRO_BITMAP *bmp = IC->get(v->image_path);
		al_draw_scaled_bitmap(bmp, 0, 0, al_get_bitmap_width(bmp), al_get_bitmap_height(bmp), 0, 0, W, H, 0);
	} else {
		al_draw_filled_rectangle(0, 0, W, H, v->placeholder_color);
		if(!v->is_closeup) draw_room_frame(*v, W, H);
		// 辨識用的牆編號：放在正面牆中間、最高那條等高線（層架頂層）的上面
		if(!v->wall_text.empty() && !v->is_closeup) {
			Rectangle f = front_wall();
			const double top_line = f.y2 - object_ratio * (f.y2 - f.y1);
			al_draw_text(big_font, al_map_rgb(60, 60, 60),
				W / 2., top_line - al_get_font_line_height(big_font) - 4, ALLEGRO_ALIGN_CENTRE, v->wall_text.c_str());
		}
	}

	// 熱點：佔位模式（沒背景圖）一律畫出框框；有圖時只有滑鼠移上去或 F1 除錯模式才畫
	// 滑鼠在工具區上時，不算指到後面的熱點
	const Hotspot *hovered = nullptr;
	if(m.x < scene_w)
		for(auto it = v->hotspots.rbegin(); it != v->hotspots.rend(); ++it)
			if(it->enabled && m.overlap(it->area)) { hovered = &*it; break; }
	for(const Hotspot &h : v->hotspots) {
		if(!h.enabled) continue;
		const Rectangle &a = h.area;
		bool is_hover = (&h == hovered);
		// 有顏色的熱點（例如門）：填色 + 外框。鏡子色的門用和鏡子一樣的外框，其他顏色用同色系深一點的外框
		ALLEGRO_COLOR edge = al_map_rgb(150, 190, 190);
		if(h.has_color) {
			unsigned char r, g, b;
			al_unmap_rgb(h.color, &r, &g, &b);
			if(!(r == 0xEC && g == 0xFF && b == 0xFF)) edge = al_map_rgb(r * 7 / 10, g * 7 / 10, b * 7 / 10);
		}
		if(h.has_color && h.rotated) {
			draw_rotated_cube(a, h.color, edge, h.text, h.text_on_right);
		} else if(h.has_color && h.shape.size() == 8) {
			draw_quad(h.shape, h.color, edge, 4);
		} else if(h.has_color) {
			if(h.depth > 0) {
				// 立體箱子（照使用者草圖的角度）：後面那圈比正面往左右各寬 depth、往上高 1.4 倍 depth，
				// 所以看得到頂面和左右兩側；先畫下、左、右、上四個面，最後畫正面蓋住多出來的部分
				const double d = h.depth, dy = h.depth * 1.4;
				const Point c[4] = {Point(a.x1, a.y1), Point(a.x2, a.y1), Point(a.x2, a.y2), Point(a.x1, a.y2)};
				const Point b[4] = {Point(a.x1 - d, a.y1 - dy), Point(a.x2 + d, a.y1 - dy), Point(a.x2 + d, a.y2 - dy), Point(a.x1 - d, a.y2 - dy)};
				unsigned char r, g, bl;
				al_unmap_rgb(h.color, &r, &g, &bl);
				const int order[4] = {2, 3, 1, 0};              // 面的編號：0 上、1 右、2 下、3 左
				const double shade[4] = {1.12, 0.78, 0.7, 0.78}; // 頂面亮一點，側面暗一點
				for(int k : order) {
					const int n = (k + 1) % 4;
					auto sc = [&](unsigned char x) { return static_cast<unsigned char>(std::min(255.0, x * shade[k])); };
					draw_quad({static_cast<float>(c[k].x), static_cast<float>(c[k].y), static_cast<float>(c[n].x), static_cast<float>(c[n].y),
						static_cast<float>(b[n].x), static_cast<float>(b[n].y), static_cast<float>(b[k].x), static_cast<float>(b[k].y)},
						al_map_rgb(sc(r), sc(g), sc(bl)), edge, 2);
				}
			}
			al_draw_filled_rectangle(a.x1, a.y1, a.x2, a.y2, h.color);
			al_draw_rectangle(a.x1, a.y1, a.x2, a.y2, edge, 4);
			if(h.grid > 0) {
				const double gx1 = a.x1 + h.grid_margin, gy1 = a.y1 + h.grid_margin;
				const double gx2 = a.x2 - h.grid_margin, gy2 = a.y2 - h.grid_margin;
				al_draw_rectangle(gx1, gy1, gx2, gy2, edge, 2);
				for(int k = 1; k < h.grid; ++k) {
					const double x = gx1 + (gx2 - gx1) * k / h.grid, y = gy1 + (gy2 - gy1) * k / h.grid;
					al_draw_line(x, gy1, x, gy2, edge, 2);
					al_draw_line(gx1, y, gx2, y, edge, 2);
				}
			}
		} else if(v->image_path.empty() && h.text.empty()) {
			al_draw_filled_rectangle(a.x1, a.y1, a.x2, a.y2, al_map_rgb(230, 230, 230));
		}
		if(v->image_path.empty() && !h.text.empty() && !h.rotated) {
			ALLEGRO_FONT *f = FC->caviar_dreams[FontSize::LARGE];
			al_draw_text(f, al_map_rgb(60, 60, 60), a.center_x(), a.center_y() - al_get_font_line_height(f) / 2.,
				ALLEGRO_ALIGN_CENTRE, h.text.c_str());
		}
		if(v->image_path.empty() && !h.has_color && !h.label.empty())
			al_draw_text(FC->caviar_dreams[FontSize::SMALL], al_map_rgb(60, 60, 60),
				a.center_x(), a.center_y() - 6, ALLEGRO_ALIGN_CENTRE, h.label.c_str());
		if(is_hover || debug_mode || (v->image_path.empty() && !h.has_color && h.text.empty())) {
			ALLEGRO_COLOR c = is_hover ? al_map_rgb(230, 140, 0) : al_map_rgb(120, 120, 120);
			if(h.shape.size() == 8) al_draw_polygon(h.shape.data(), 4, ALLEGRO_LINE_JOIN_ROUND, c, is_hover ? 3 : 1, 1);
			else al_draw_rectangle(a.x1, a.y1, a.x2, a.y2, c, is_hover ? 3 : 1);
		}
	}

	// 返回按鈕（特寫視角才有；左右轉向按鈕在右側欄）
	if(v->is_closeup) draw_arrow_button(btn_back, 2, m.overlap(btn_back));

	// 左上角：視角名稱；下方：滑鼠指到的熱點名稱
	al_draw_text(FC->caviar_dreams[FontSize::MEDIUM], al_map_rgb(60, 60, 60), 12, 10, 0, v->title.c_str());
	if(hovered && !hovered->label.empty())
		al_draw_text(FC->caviar_dreams[FontSize::MEDIUM], al_map_rgb(230, 140, 0),
			W / 2., v->is_closeup ? H - 100 : H - 50, ALLEGRO_ALIGN_CENTRE, hovered->label.c_str());

	// 提示文字
	if(message_timer > 0) {
		ALLEGRO_FONT *font = FC->caviar_dreams[FontSize::MEDIUM];
		int tw = al_get_text_width(font, message.c_str()), th = al_get_font_line_height(font);
		float y = H - 160;
		al_draw_filled_rounded_rectangle(W / 2. - tw / 2. - 16, y - 8, W / 2. + tw / 2. + 16, y + th + 8, 8, 8,
			al_map_rgba(30, 30, 30, 210));
		al_draw_text(font, al_map_rgb(255, 255, 255), W / 2., y, ALLEGRO_ALIGN_CENTRE, message.c_str());
	}

	draw_sidebar();

	if(debug_mode) {
		al_draw_textf(FC->courier_new[FontSize::MEDIUM], al_map_rgb(0, 140, 0), W - 12, 10, ALLEGRO_ALIGN_RIGHT,
			"(%d, %d)", (int)m.x, (int)m.y);
	}
}

/**
 * @brief 右側欄：選單按鈕、遊戲時間（分:秒）、物品欄。
 */
void
ViewManager::draw_sidebar() {
	DataCenter *DC = DataCenter::get_instance();
	FontCenter *FC = FontCenter::get_instance();
	const int W = DC->window_width, H = DC->window_height;
	const Point &m = DC->mouse;
	const ALLEGRO_COLOR line = al_map_rgb(20, 20, 20);
	const ALLEGRO_COLOR text = al_map_rgb(235, 235, 235);

	al_draw_filled_rectangle(scene_w, 0, W, H, al_map_rgb(45, 45, 50));
	al_draw_line(scene_w, 0, scene_w, H, line, 3);

	// 選單按鈕
	bool hover = m.overlap(btn_menu);
	al_draw_filled_rounded_rectangle(btn_menu.x1, btn_menu.y1, btn_menu.x2, btn_menu.y2, 8, 8,
		hover ? al_map_rgb(230, 140, 0) : al_map_rgb(0xBE, 0xBE, 0xBE));
	al_draw_text(FC->caviar_dreams[FontSize::MEDIUM], al_map_rgb(255, 255, 255),
		btn_menu.center_x(), btn_menu.center_y() - al_get_font_line_height(FC->caviar_dreams[FontSize::MEDIUM]) / 2.,
		ALLEGRO_ALIGN_CENTRE, "MENU");

	// 遊戲時間
	int sec = static_cast<int>(play_frames / DC->FPS);
	al_draw_textf(FC->courier_new[FontSize::LARGE], text, (scene_w + W) / 2., 85, ALLEGRO_ALIGN_CENTRE,
		"%02d:%02d", sec / 60, sec % 60);

	// 物品欄標題（上下各一條線）
	al_draw_line(scene_w, 140, W, 140, line, 3);
	al_draw_text(FC->caviar_dreams[FontSize::MEDIUM], text, scene_w + 14, 148, 0, "ITEMS:");
	al_draw_line(scene_w, 182, W, 182, line, 3);

	// 左右轉向（只有主要視角能轉）
	if(!get_view(current)->is_closeup) {
		draw_arrow_button(btn_left, 0, in_circle(m, btn_left));
		draw_arrow_button(btn_right, 1, in_circle(m, btn_right));
	}

	inventory.draw(m);
}
