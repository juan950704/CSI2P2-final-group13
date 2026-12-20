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
	if(zoom_font) al_destroy_font(zoom_font);
	popup = nullptr;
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
	popup = nullptr;
	popups.clear();
	items.clear();
	flags.clear();
	lasers.clear();
	active_lasers.clear();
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
	close_popup(); // 換視角時關掉跳出式特寫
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
		// 放進物品欄時不顯示文字（使用者 2026-12-18 要求）
	};
	add_hotspot(view_id, h);
}

void
ViewManager::add_item(std::unique_ptr<PickupItem> item) {
	PickupItem *it = item.get();
	ItemInfo info;
	info.id = it->id();
	info.name = it->name();
	info.color = it->color();
	info.icon = [it](const Rectangle &r) { it->draw_icon(r); };
	inventory.define_item(info);
	for(const auto &p : it->places()) {
		Hotspot h;
		h.area = p.second;
		h.label = it->name();
		h.id = it->id();
		if(it->draws_itself()) {
			const std::string view_id = p.first;
			h.painter = [this, it, view_id](const Rectangle &a) { it->draw_in_room(*this, view_id, a); };
		} else {
			h.invisible = true; // 外觀由房間的其他程式畫好了
		}
		h.on_click = [this, it]() { it->pick_up(*this); };
		add_hotspot(p.first, h);
	}
	items.push_back(std::move(item));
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
	// 有登記同名的跳出式特寫（add_popup 用道具 id 當名字）就打開它
	if(popups.count(item_id)) {
		open_popup(item_id);
		return;
	}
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
	if(text.empty()) return; // 沒有字就不要跳出空的對話框（例如再點一次沒有名稱也沒有特寫的道具）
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
	// 放大特寫打開時：Esc 或下方向鍵關掉（不會離開遊戲）
	if(popup) {
		bool close = (DC->key_state[ALLEGRO_KEY_DOWN] && !DC->prev_key_state[ALLEGRO_KEY_DOWN])
			|| (DC->key_state[ALLEGRO_KEY_ESCAPE] && !DC->prev_key_state[ALLEGRO_KEY_ESCAPE]);
		if(close) { close_popup(); return; }
	}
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

	const Point &m = DC->mouse;
	// 右鍵：放下手上的道具
	if(DC->mouse_state[2] && !DC->prev_mouse_state[2]) inventory.selected = -1;

	// 只處理「這一幀剛按下」的左鍵，避免切換後同一次點擊又觸發新畫面的熱點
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
		click_inventory_slot(i);
		return;
	}

	// 跳出式特寫打開時：點擊交給特寫處理（Closeup::on_click），回傳 true 就關掉
	// 手上拿著道具點框裡面：交給 Closeup::on_use（用掉了就放下道具，不能用就什麼都不顯示，使用者 2026-12-18 要求拿掉所有 Nothing happens）
	const std::string held = inventory.selected_id();
	if(popup) {
		if(!held.empty() && m.overlap(popup->panel())) {
			if(popup->on_use(m, held)) inventory.selected = -1;
			return;
		}
		if(popup->on_click(m)) close_popup();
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
		// 有設定跳出式特寫的熱點：打開特寫（優先：就算手上拿著道具也只是打開特寫，要在特寫裡再點一次才會使用）
		if(!h.zoom.empty()) {
			open_popup(h.zoom);
			return;
		}
		// 手上拿著道具：這個熱點能用就使用，不能用就什麼都不做（道具還拿在手上，按右鍵放下）
		if(!held.empty()) {
			if(h.on_use && h.on_use(held)) inventory.selected = -1;
			return;
		}
		if(h.on_click) h.on_click();
		if(!h.target.empty()) go_to(h.target);
		return;
	}
	// 手上拿著道具點到空的地方
}

void
ViewManager::click_inventory_slot(int i) {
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
// 角落鏡子和層架的大小：寬 corner_w（沿正面牆）、深 corner_d（沿側牆往玩家這邊），畫面上看起來底面是正方形
static constexpr double corner_w = 0.09, corner_d = 0.5;
// 層架第 i 層木板的高度（0 最下層，4 最上層），和 draw_shelf 一樣
static double
shelf_board_height(int i) {
	return 0.03 + (object_ratio - 0.03) * i / 4;
}

/**
 * @brief 層架上的一個小箱子（用層架自己的座標）。
 * @details a：左右，0 = 靠房間中間那根柱子、1 = 貼著側牆；b：前後，0 = 貼著正面牆、1 = 層架最前面；
 * level：放在第幾層木板（0 最下層，4 最上層）；height：箱子的高（佔牆高的比例）；
 * base：底部離木板多高（疊在別的東西上面時用，佔牆高的比例）。
 */
struct ShelfBox
{
	double a1, a2, b1, b2;
	int level;
	double height;
	double base;
};
// 魔術方塊：放在從上數第二層，靠中間柱子那邊
static const ShelfBox rubik_box = {0.12, 0.62, 0.3, 0.8, 3, 0.07, 0};
// 電池座（照使用者的示意圖，兩個視角擺法不同）：
//   右邊層架（第 1 面朝北看）：扁扁的小盒子，疊在魔術方塊的頂上
//   左邊層架（第 2 面朝東看）：在魔術方塊旁邊、貼著側牆的直立小盒子
static const ShelfBox holder_on_cube = {0.27, 0.47, 0.42, 0.68, 3, 0.03, 0.07};
static const ShelfBox holder_beside = {0.72, 0.92, 0.5, 0.72, 3, 0.085, 0};
// 層架最下層的紅色 USB：紅色的頭（cap）+ 銀色的接頭（plug），接頭朝北牆。
// 同一個 USB 在兩個視角看起來要轉 90 度（使用者 2026-12-16 要求）：
//   右邊層架（第 1 面朝北看）：接頭朝正面牆（遠離玩家），看到的是 USB 的頭那一端
//   左邊層架（第 2 面朝東看）：北牆是左邊的側牆，USB 橫躺、接頭朝側牆，看到的是 USB 的長邊
// 換算：左邊層架的 a = 1 - 右邊層架的 b，b = 1 - 右邊層架的 a
static const ShelfBox usb_cap_box_right = {0.33, 0.59, 0.48, 0.68, 0, 0.014, 0};
static const ShelfBox usb_plug_box_right = {0.35, 0.57, 0.30, 0.48, 0, 0.013, 0};
static const ShelfBox usb_cap_box_left = {0.32, 0.52, 0.41, 0.67, 0, 0.014, 0};
static const ShelfBox usb_plug_box_left = {0.52, 0.70, 0.43, 0.65, 0, 0.013, 0};
// 數字鍵盤：平放在層架下面數來第二層（level 1），黑色扁盒子（使用者 2026-12-16 要求）
static const ShelfBox keypad_box = {0.18, 0.58, 0.38, 0.88, 1, 0.012, 0};
// 密碼櫃（使用者 2026-12-18 要求）：隔間一東北角層架、紅色 USB 上面那層（level 1），金屬灰的小保險櫃，幾乎佔滿那層
static const ShelfBox safe_box = {0.1, 0.9, 0.12, 0.88, 1, 0.12, 0};
static const ShelfBox &usb_cap_box(bool left) { return left ? usb_cap_box_left : usb_cap_box_right; }
static const ShelfBox &usb_plug_box(bool left) { return left ? usb_plug_box_left : usb_plug_box_right; }
static const ShelfBox &
holder_box_for(bool left) {
	return left ? holder_beside : holder_on_cube;
}

Point
ViewManager::room_point(double t, double u, double h) const {
	const int W = scene_w, H = DataCenter::get_instance()->window_height;
	Rectangle f = front_wall();
	const double left = f.x1 * (1 - t), right = f.x2 + (W - f.x2) * t;
	const double top = f.y1 * (1 - t), bottom = f.y2 + (H - f.y2) * t;
	return Point(left + (right - left) * u, bottom - (bottom - top) * h);
}

/**
 * @brief 層架上小箱子的 8 個角。前 4 個是底面、後 4 個是頂面，順序都是：
 * 後內、後外、前外、前內（內 = 靠房間中間，外 = 貼側牆；後 = 靠正面牆，前 = 靠玩家）。
 */
LaserPoint
ViewManager::rubik_face_center(bool left, bool front) const {
	const double u_in = left ? corner_w : 1 - corner_w, u_out = left ? 0 : 1;
	auto u_of = [&](double a) { return u_in + (u_out - u_in) * a; };
	if(front) return LaserPoint{rubik_box.b2 * corner_d, u_of((rubik_box.a1 + rubik_box.a2) / 2)};
	return LaserPoint{(rubik_box.b1 + rubik_box.b2) / 2 * corner_d, u_of(rubik_box.a1)};
}

LaserPoint
ViewManager::rubik_hole(bool left) const {
	const double u_in = left ? corner_w : 1 - corner_w, u_out = left ? 0 : 1;
	auto u_of = [&](double a) { return u_in + (u_out - u_in) * a; };
	if(left) // 左邊層架（朝東看）：藍色面是正面，洞在正面中間
		return LaserPoint{rubik_box.b2 * corner_d, u_of((rubik_box.a1 + rubik_box.a2) / 2)};
	// 右邊層架（朝北看）：藍色面是朝房間中間的內側面
	return LaserPoint{(rubik_box.b1 + rubik_box.b2) / 2 * corner_d, u_of(rubik_box.a1)};
}

double
ViewManager::rubik_hole_height() const {
	return shelf_board_height(rubik_box.level) + rubik_box.base + rubik_box.height / 2;
}

void
ViewManager::set_laser(const std::string &id, bool on) {
	GAME_ASSERT(lasers.count(id), "laser pattern not found: %s", id.c_str());
	if(on) active_lasers.insert(id);
	else active_lasers.erase(id);
}

/**
 * @brief 畫目前打開的雷射：每段折線切成很多小段，每小段畫成一塊四邊形，越靠近玩家（t 越大）越粗，中間再畫一條淺色的亮芯。
 */
void
ViewManager::draw_lasers(const View &v) {
	if(v.is_closeup) return;
	const Rectangle f = front_wall();
	const double fh = f.y2 - f.y1;
	// 光束可以延伸到畫面外（路徑的端點寫得比較遠），只畫在房間畫面裡，不要蓋到右邊的道具欄
	int cx, cy, cw, ch;
	al_get_clipping_rectangle(&cx, &cy, &cw, &ch);
	al_set_clipping_rectangle(0, 0, static_cast<int>(scene_w), DataCenter::get_instance()->window_height);
	// 先畫在這個視角要被蓋住的雷射（LaserPattern::under_views），再畫其他的
	std::vector<std::string> order;
	for(const std::string &id : active_lasers)
		if(lasers.at(id).under_views.count(v.id)) order.push_back(id);
	for(const std::string &id : active_lasers)
		if(!lasers.at(id).under_views.count(v.id)) order.push_back(id);
	for(const std::string &id : order) {
		const LaserPattern &lp = lasers.at(id);
		unsigned char r, g, b;
		al_unmap_rgb(lp.color, &r, &g, &b);
		const ALLEGRO_COLOR core = al_map_rgb((r + 255 * 2) / 3, (g + 255 * 2) / 3, (b + 255 * 2) / 3);
		// 朝玩家方向的光束（LaserCone）：和一般光束一樣外面深、中間一條淺色的亮芯（亮芯是 0.35 倍粗）。
		// 上緣接著橫的光束時，上緣畫一個圓把轉角補圓，看起來是同一道光轉彎
		auto draw_cones = [&]() {
			auto ic = lp.cones.find(v.id);
			if(ic == lp.cones.end()) return;
			const double fw = f.x2 - f.x1;
			for(const LaserCone &c : ic->second) {
				const float x1 = f.x1 + c.x1 * fw, y1 = f.y1 + c.y1 * fh;
				const float x2 = f.x1 + c.x2 * fw, y2 = f.y1 + c.y2 * fh;
				for(int pass = 0; pass < 2; ++pass) {
					const float k = pass == 0 ? 1.0f : 0.35f, h1 = c.half1 * fw * k, rr = c.r * fw * k;
					const ALLEGRO_COLOR col = pass == 0 ? lp.color : core;
					al_draw_filled_triangle(x1 - h1, y1, x1 + h1, y1, x2 + rr, y2, col);
					al_draw_filled_triangle(x1 - h1, y1, x2 + rr, y2, x2 - rr, y2, col);
					al_draw_filled_circle(x1, y1, h1, col);
					al_draw_filled_circle(x2, y2, rr, col);
				}
				al_draw_circle(x2, y2, c.r * fw, al_map_rgb(255, 255, 255), 1.5f);
			}
		};
		// 畫面上的折線（LaserPattern::strips）：每段畫成有寬度的長條，中間的轉角補一個圓，外面深、中間淺
		auto is = lp.strips.find(v.id);
		if(is != lp.strips.end()) {
			const double fw = f.x2 - f.x1;
			for(const LaserPattern::Strip &st : is->second)
				for(int pass = 0; pass < 2; ++pass) {
					const double k = pass == 0 ? 1.0 : 0.35;
					auto hw = [&](size_t i) { return static_cast<float>((st.halves.empty() ? st.half : st.halves[i]) * fw * k); };
					const ALLEGRO_COLOR col = pass == 0 ? lp.color : core;
					for(size_t i = 0; i + 1 < st.pts.size(); ++i) {
						const float ax = f.x1 + st.pts[i].first * fw, ay = f.y1 + st.pts[i].second * fh;
						const float bx = f.x1 + st.pts[i + 1].first * fw, by = f.y1 + st.pts[i + 1].second * fh;
						const float len = std::max(1e-3f, std::hypot(bx - ax, by - ay)), ux = -(by - ay) / len, uy = (bx - ax) / len;
						const float ha = hw(i), hb = hw(i + 1);
						al_draw_filled_triangle(ax + ux * ha, ay + uy * ha, bx + ux * hb, by + uy * hb, bx - ux * hb, by - uy * hb, col);
						al_draw_filled_triangle(ax + ux * ha, ay + uy * ha, bx - ux * hb, by - uy * hb, ax - ux * ha, ay - uy * ha, col);
						if(i > 0) al_draw_filled_circle(ax, ay, ha, col);
					}
				}
		}
		auto it = lp.paths.find(v.id);
		if(it == lp.paths.end()) {
			draw_cones();
			continue;
		}
		for(const std::vector<LaserPoint> &path : it->second) {
			// 沿著折線取樣：畫面上的點和那裡的粗細
			std::vector<Point> pts;
			std::vector<double> half;
			for(size_t i = 0; i + 1 < path.size(); ++i) {
				const int steps = 24;
				for(int k = (i == 0 ? 0 : 1); k <= steps; ++k) {
					const double s = static_cast<double>(k) / steps;
					const double t = path[i].t + (path[i + 1].t - path[i].t) * s;
					const double u = path[i].u + (path[i + 1].u - path[i].u) * s;
					pts.push_back(room_point(t, u, lp.h));
					const double wall_h = room_point(t, u, 0).y - room_point(t, u, 1).y; // 這個深度的牆高
					half.push_back(lp.width / 2 * wall_h / fh);
				}
			}
			for(int pass = 0; pass < 2; ++pass) { // 0：光束，1：中間的亮芯
				const double k = pass == 0 ? 1.0 : 0.35;
				const ALLEGRO_COLOR c = pass == 0 ? lp.color : core;
				for(size_t i = 0; i + 1 < pts.size(); ++i) {
					const float q[8] = {
						static_cast<float>(pts[i].x), static_cast<float>(pts[i].y - half[i] * k),
						static_cast<float>(pts[i + 1].x), static_cast<float>(pts[i + 1].y - half[i + 1] * k),
						static_cast<float>(pts[i + 1].x), static_cast<float>(pts[i + 1].y + half[i + 1] * k),
						static_cast<float>(pts[i].x), static_cast<float>(pts[i].y + half[i] * k)};
					al_draw_filled_triangle(q[0], q[1], q[2], q[3], q[4], q[5], c);
					al_draw_filled_triangle(q[0], q[1], q[4], q[5], q[6], q[7], c);
				}
			}
		}
		draw_cones(); // 畫在橫的光束上面，轉角的圓才蓋得住橫光束的尾端
	}
	al_set_clipping_rectangle(cx, cy, cw, ch);
}

void
ViewManager::shelf_box_corners(bool left, const ShelfBox &box, Point out[8]) const {
	const double u_in = left ? corner_w : 1 - corner_w, u_out = left ? 0 : 1;
	auto u_of = [&](double a) { return u_in + (u_out - u_in) * a; };
	const double h1 = shelf_board_height(box.level) + box.base, h2 = h1 + box.height;
	const double t_back = box.b1 * corner_d, t_front = box.b2 * corner_d;
	const double u_a[4] = {u_of(box.a1), u_of(box.a2), u_of(box.a2), u_of(box.a1)};
	const double t_a[4] = {t_back, t_back, t_front, t_front};
	for(int k = 0; k < 4; ++k) {
		out[k] = room_point(t_a[k], u_a[k], h1);
		out[k + 4] = room_point(t_a[k], u_a[k], h2);
	}
}

// 8 個角的外框，當熱點範圍用
static Rectangle
bounds_of(const Point p[8]) {
	double x1 = p[0].x, y1 = p[0].y, x2 = p[0].x, y2 = p[0].y;
	for(int k = 1; k < 8; ++k) {
		x1 = std::min(x1, p[k].x); x2 = std::max(x2, p[k].x);
		y1 = std::min(y1, p[k].y); y2 = std::max(y2, p[k].y);
	}
	return Rectangle(x1, y1, x2, y2);
}

/**
 * @brief 牆上電池座（第二顆魔方用，兩格）的位置：沿著牆離角落 d1 ~ d2（用正面牆的 u 當單位），高度 h1 ~ h2。
 * @details 掛在層架旁邊、比魔方頂面高一點。同一個位置在兩個視角裡：
 * 朝東看是正面牆的右邊（u = 1 - d），朝南看是左側牆（t = d 換算成側牆深度，層架在兩邊的大小比例是 corner_d / corner_w）。
 */
static constexpr double wall_holder_d1 = 0.105, wall_holder_d2 = 0.15, wall_holder_h1 = 0.585, wall_holder_h2 = 0.665;

void
ViewManager::wall_holder_corners(bool on_front, Point out[4]) const {
	const double h1 = wall_holder_h1, h2 = wall_holder_h2;
	if(on_front) {
		const double u1 = 1 - wall_holder_d2, u2 = 1 - wall_holder_d1; // 左邊離角落比較遠
		out[0] = room_point(0, u1, h2); out[1] = room_point(0, u2, h2);
		out[2] = room_point(0, u2, h1); out[3] = room_point(0, u1, h1);
	} else {
		const double k = corner_d / corner_w;
		const double t_far = wall_holder_d2 * k, t_near = wall_holder_d1 * k; // t 越大越靠近玩家（畫面左邊）
		out[0] = room_point(t_far, 0, h2); out[1] = room_point(t_near, 0, h2);
		out[2] = room_point(t_near, 0, h1); out[3] = room_point(t_far, 0, h1);
	}
}

Rectangle
ViewManager::wall_holder_area(bool on_front) const {
	Point q[4];
	wall_holder_corners(on_front, q);
	double x1 = q[0].x, y1 = q[0].y, x2 = q[0].x, y2 = q[0].y;
	for(const Point &pt : q) { x1 = std::min(x1, pt.x); x2 = std::max(x2, pt.x); y1 = std::min(y1, pt.y); y2 = std::max(y2, pt.y); }
	return Rectangle(x1, y1, x2, y2);
}

/**
 * @brief 畫牆上的兩格電池座：深灰色的板子貼在牆上，左右各一條放電池的凹槽（跟第一顆的電池座同樣式）。
 */
void
ViewManager::draw_wall_holder(bool on_front) {
	Point q[4];
	wall_holder_corners(on_front, q);
	const ALLEGRO_COLOR black = al_map_rgb(20, 20, 20);
	draw_face(q[0], q[1], q[2], q[3], al_map_rgb(70, 70, 75), black, 0);
	// 兩格凹槽：把正面左右平分，每一半用 draw_battery_slot 畫（側牆上是梯形，用中間的高度近似成長方形）
	auto lerp = [](const Point &a, const Point &b, double k) { return Point(a.x + (b.x - a.x) * k, a.y + (b.y - a.y) * k); };
	for(int i = 0; i < 2; ++i) {
		const double k1 = i * 0.5, k2 = k1 + 0.5;
		Point top1 = lerp(q[0], q[1], k1), top2 = lerp(q[0], q[1], k2), bot1 = lerp(q[3], q[2], k1), bot2 = lerp(q[3], q[2], k2);
		const double x1 = std::min(top1.x, top2.x), x2 = std::max(top1.x, top2.x);
		const double y1 = (top1.y + top2.y) / 2, y2 = (bot1.y + bot2.y) / 2;
		draw_battery_slot(x1, y1, x2, y2);
		if(flag(i == 0 ? GameFlag::battery2_left : GameFlag::battery2_right)) draw_battery_in_slot(x1, y1, x2, y2);
	}
}

Rectangle
ViewManager::rubik_area(bool left) const {
	Point p[8];
	shelf_box_corners(left, rubik_box, p);
	return bounds_of(p);
}

Rectangle
ViewManager::shelf_usb_area(bool left) const {
	Point p[16];
	shelf_box_corners(left, usb_cap_box(left), p);
	shelf_box_corners(left, usb_plug_box(left), p + 8);
	Rectangle a = bounds_of(p), b = bounds_of(p + 8);
	// 東西很小，點擊範圍往外多留幾像素比較好點
	return Rectangle(std::min(a.x1, b.x1) - 6, std::min(a.y1, b.y1) - 6, std::max(a.x2, b.x2) + 6, std::max(a.y2, b.y2) + 6);
}

Rectangle
ViewManager::shelf_safe_area(bool left) const {
	Point p[8];
	shelf_box_corners(left, safe_box, p);
	return bounds_of(p);
}

Rectangle
ViewManager::shelf_keypad_area(bool left) const {
	Point p[8];
	shelf_box_corners(left, keypad_box, p);
	const Rectangle a = bounds_of(p);
	// 線往後、往側牆那邊拖出去，範圍往外多留一點
	const Point c = room_point(0.12 * corner_d, left ? corner_w * 0.1 : 1 - corner_w * 0.1, shelf_board_height(1));
	return Rectangle(std::min(a.x1, c.x) - 6, std::min(a.y1, c.y) - 6, std::max(a.x2, c.x) + 6, std::max(a.y2, c.y) + 6);
}

Rectangle
ViewManager::battery_holder_area(bool left) const {
	Point p[8];
	shelf_box_corners(left, holder_box_for(left), p);
	return bounds_of(p);
}

// 畫一個面（四邊形 p0-p1-p2-p3），grid > 0 時畫 grid x grid 的分隔線（魔術方塊的小格子）
void
draw_face(const Point &p0, const Point &p1, const Point &p2, const Point &p3, ALLEGRO_COLOR fill, ALLEGRO_COLOR edge, int grid, float thickness) {
	draw_quad({static_cast<float>(p0.x), static_cast<float>(p0.y), static_cast<float>(p1.x), static_cast<float>(p1.y),
		static_cast<float>(p2.x), static_cast<float>(p2.y), static_cast<float>(p3.x), static_cast<float>(p3.y)}, fill, edge, thickness);
	auto lerp = [](const Point &a, const Point &b, double k) { return Point(a.x + (b.x - a.x) * k, a.y + (b.y - a.y) * k); };
	for(int i = 1; i < grid; ++i) {
		const double k = static_cast<double>(i) / grid;
		Point a = lerp(p0, p1, k), b = lerp(p3, p2, k), c = lerp(p0, p3, k), d = lerp(p1, p2, k);
		al_draw_line(a.x, a.y, b.x, b.y, edge, thickness);
		al_draw_line(c.x, c.y, d.x, d.y, edge, thickness);
	}
}

/**
 * @brief 單顆電池座（照使用者的參考圖）正面的細節：一條幾乎整個高度的長凹槽，
 * 上端是金屬彈簧（負極），下端是圓形金屬接點（正極）。線條粗細跟著大小變，房間裡和特寫裡都能用。
 */
void
draw_battery_slot(double fx1, double fy1, double fx2, double fy2) {
	const double fw = fx2 - fx1, fh = fy2 - fy1;
	const double k = std::max(1.0, fw / 14);                  // 線的粗細倍數（房間裡的小電池座是 1）
	const double sx1 = fx1 + fw * 0.18, sx2 = fx2 - fw * 0.18, sy1 = fy1 + fh * 0.05, sy2 = fy2 - fh * 0.05;
	const double r = std::min(fw * 0.25, 4.0 * k);
	// 凹槽：深色，左邊加一條暗邊、右邊一條亮邊，看起來是往內凹的弧面
	al_draw_filled_rounded_rectangle(sx1, sy1, sx2, sy2, r, r, al_map_rgb(32, 32, 36));
	al_draw_line(sx1 + 1.5 * k, sy1 + r, sx1 + 1.5 * k, sy2 - r, al_map_rgb(15, 15, 18), 2 * k);
	al_draw_line(sx2 - 1.5 * k, sy1 + r, sx2 - 1.5 * k, sy2 - r, al_map_rgb(95, 95, 100), k);
	al_draw_rounded_rectangle(sx1, sy1, sx2, sy2, r, r, al_map_rgb(20, 20, 20), k);
	const ALLEGRO_COLOR metal = al_map_rgb(205, 205, 210), metal_dark = al_map_rgb(140, 140, 148);
	const double mx = (sx1 + sx2) / 2, mw = (sx2 - sx1) * 0.32;
	// 上端彈簧：三圈疊起來的扁橢圓
	for(int i = 0; i < 3; ++i) {
		const double cy = sy1 + fh * (0.04 + 0.035 * i);
		al_draw_ellipse(mx, cy, mw, std::max(1.0, fh * 0.014), i == 1 ? metal : metal_dark, 1.2 * k);
	}
	// 下端接點：一個實心的金屬圓片
	const double by = sy2 - fh * 0.045;
	al_draw_filled_ellipse(mx, by, mw, std::max(1.2, fh * 0.02), metal);
	al_draw_ellipse(mx, by, mw, std::max(1.2, fh * 0.02), metal_dark, k);
}

void
draw_battery_in_slot(double fx1, double fy1, double fx2, double fy2) {
	const double fw = fx2 - fx1, fh = fy2 - fy1;
	// 跟 draw_battery_slot 的凹槽同一個範圍，左右再縮一點
	const double x1 = fx1 + fw * 0.22, x2 = fx2 - fw * 0.22, y1 = fy1 + fh * 0.08, y2 = fy2 - fh * 0.08;
	const double w = x2 - x1, h = y2 - y1, rad = w * 0.25;
	const double nub = h * 0.04, cap_y = y1 + nub + h * 0.2; // 上面是正極：凸點 + 銀色那段
	const ALLEGRO_COLOR dark = al_map_rgb(20, 20, 20), blue = al_map_rgb(40, 70, 160), silver = al_map_rgb(205, 205, 210);
	const float lw = static_cast<float>(std::max(1.0, w / 14));
	al_draw_filled_rectangle(x1 + w * 0.3, y1, x2 - w * 0.3, y1 + nub + 1, silver); // 正極凸點
	al_draw_filled_rounded_rectangle(x1, y1 + nub, x2, y2, rad, rad, silver);
	al_draw_filled_rounded_rectangle(x1, cap_y, x2, y2, rad, rad, blue);
	al_draw_filled_rectangle(x1, cap_y, x2, cap_y + rad, blue);
	// 圓柱的亮面（左邊）
	al_draw_line(x1 + w * 0.25, cap_y + rad, x1 + w * 0.25, y2 - rad, al_map_rgba(255, 255, 255, 110), static_cast<float>(std::max(1.0, w * 0.12)));
	al_draw_rounded_rectangle(x1, y1 + nub, x2, y2, rad, rad, dark, lw);
	al_draw_line(x1, cap_y, x2, cap_y, dark, lw);
}

/**
 * @brief 畫層架上的東西：最下層的 USB（View::usb_left / usb_right），魔術方塊和電池座（View::rubik_left / rubik_right 有設的那邊）。
 * @details 只畫看得到的三個面：頂面、朝玩家的正面、朝房間中間的內側面。
 */
void
ViewManager::draw_shelf_items(bool left) {
	const View *v = get_view(current);
	const ALLEGRO_COLOR black = al_map_rgb(20, 20, 20);
	Point p[8];
	// 最下層的紅色 USB（照使用者給的圖：紅色的頭 + 銀色的接頭，接頭頂面有兩個方孔），平放、接頭朝牆
	if(left ? v->usb_left : v->usb_right) {
		// 比例照使用者的圖：頭短、只比接頭厚一點點，接頭不長但要夠厚（使用者說頭太大太厚、金屬太薄；接頭要加厚不是加長）
		const ShelfBox &cap = usb_cap_box(left), &plug = usb_plug_box(left);
		Point q[8];
		shelf_box_corners(left, plug, q);
		draw_face(q[7], q[6], q[5], q[4], al_map_rgb(205, 205, 210), al_map_rgb(70, 70, 75), 1);
		draw_face(q[7], q[6], q[2], q[3], al_map_rgb(165, 165, 170), al_map_rgb(70, 70, 75), 1);
		draw_face(q[4], q[7], q[3], q[0], al_map_rgb(140, 140, 145), al_map_rgb(70, 70, 75), 1);
		// 接頭頂面的兩個方孔
		for(int k = 0; k < 2; ++k) {
			const double s1 = 0.2 + k * 0.4, s2 = s1 + 0.2;
			auto lerp = [&](const Point &a, const Point &b, double t) { return Point(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t); };
			// 兩個方孔沿著接頭的寬排開：右邊層架接頭的寬是左右方向（q4 -> q5），左邊層架橫躺，寬是前後方向（q4 -> q7）
			const Point &w0 = q[4], &w1 = left ? q[7] : q[5], &l0 = left ? q[5] : q[7], &l1 = q[6];
			const Point a0 = lerp(w0, w1, s1), a1 = lerp(w0, w1, s2), b0 = lerp(l0, l1, s1), b1 = lerp(l0, l1, s2);
			draw_face(lerp(a0, b0, 0.3), lerp(a1, b1, 0.3), lerp(a1, b1, 0.7), lerp(a0, b0, 0.7), al_map_rgb(60, 60, 65), al_map_rgb(60, 60, 65), 0);
		}
		shelf_box_corners(left, cap, q);
		draw_face(q[7], q[6], q[5], q[4], al_map_rgb(235, 50, 55), al_map_rgb(120, 20, 25), 1);
		draw_face(q[7], q[6], q[2], q[3], al_map_rgb(200, 30, 40), al_map_rgb(120, 20, 25), 1);
		draw_face(q[4], q[7], q[3], q[0], al_map_rgb(170, 25, 35), al_map_rgb(120, 20, 25), 1);
	}
	// 下面數來第二層的數字鍵盤（使用者 2026-12-16 要求）：黑色扁盒子，頂面 4 x 5 個灰色按鍵，後面拖一條黑色的線
	if(left ? v->keypad_left : v->keypad_right) {
		const double u_in = left ? corner_w : 1 - corner_w, u_out = left ? 0 : 1, hb = shelf_board_height(1) + 0.001;
		auto board_pt = [&](double a, double b) { return room_point(b * corner_d, u_in + (u_out - u_in) * a, hb); };
		// 線：從鍵盤後緣中間往後，繞到靠側牆那邊再往前一點，最後一個灰色的接頭
		const double ca = (keypad_box.a1 + keypad_box.a2) / 2;
		const Point cable[5] = {board_pt(ca, keypad_box.b1), board_pt(ca, 0.18), board_pt(0.78, 0.12), board_pt(0.88, 0.3), board_pt(0.86, 0.5)};
		for(int i = 0; i < 4; ++i) al_draw_line(cable[i].x, cable[i].y, cable[i + 1].x, cable[i + 1].y, al_map_rgb(15, 15, 15), 2.5f);
		al_draw_filled_circle(cable[4].x, cable[4].y, 3, al_map_rgb(150, 150, 155));
		Point q[8];
		shelf_box_corners(left, keypad_box, q);
		draw_face(q[7], q[6], q[5], q[4], al_map_rgb(25, 25, 28), black, 1);
		draw_face(q[7], q[6], q[2], q[3], al_map_rgb(15, 15, 18), black, 0);
		draw_face(q[4], q[7], q[3], q[0], al_map_rgb(15, 15, 18), black, 0);
		// 頂面的按鍵：q4 後緣內側、q5 後緣外側、q6 前緣外側、q7 前緣內側，用雙線性內插排 4 欄 x 5 列
		auto top = [&](double x, double y) {
			const Point a(q[4].x + (q[5].x - q[4].x) * x, q[4].y + (q[5].y - q[4].y) * x);
			const Point b(q[7].x + (q[6].x - q[7].x) * x, q[7].y + (q[6].y - q[7].y) * x);
			return Point(a.x + (b.x - a.x) * y, a.y + (b.y - a.y) * y);
		};
		for(int r = 0; r < 5; ++r)
			for(int c = 0; c < 4; ++c) {
				const double x1 = 0.1 + c * 0.21, x2 = x1 + 0.15, y1 = 0.22 + r * 0.155, y2 = y1 + 0.11;
				draw_face(top(x1, y1), top(x2, y1), top(x2, y2), top(x1, y2), al_map_rgb(85, 85, 90), al_map_rgb(85, 85, 90), 0);
			}
	}
	// 紅色 USB 上面那層的密碼櫃（使用者 2026-12-18 要求）：金屬灰的箱子，朝玩家那面是門，門上一塊小小的密碼面板。
	// 打開（GameFlag::shelf_safe_open）後門那面變成深色的洞（裡面目前是空的）
	if(left ? v->safe_left : v->safe_right) {
		Point q[8];
		shelf_box_corners(left, safe_box, q);
		const ALLEGRO_COLOR edge = al_map_rgb(60, 62, 66);
		draw_face(q[7], q[6], q[5], q[4], al_map_rgb(200, 202, 207), edge, 0, 1.5f); // 頂面
		draw_face(q[4], q[7], q[3], q[0], al_map_rgb(140, 142, 148), edge, 0, 1.5f); // 內側面
		draw_face(q[7], q[6], q[2], q[3], al_map_rgb(170, 172, 178), edge, 0, 1.5f); // 正面（門）
		auto lerp = [](const Point &a, const Point &b, double k) { return Point(a.x + (b.x - a.x) * k, a.y + (b.y - a.y) * k); };
		// 正面上的點：x 0 = 內側（q7 / q3）、1 = 外側（q6 / q2），y 0 = 上、1 = 下
		auto fp = [&](double x, double y) { return lerp(lerp(q[7], q[6], x), lerp(q[3], q[2], x), y); };
		// 密碼櫃的門（鎖面）朝南（使用者 2026-12-18 指正）：朝北看（右邊層架，第 1 面）是正對玩家的正面；
		// 朝東看（左邊層架，第 2 面）門在朝房間中間的那個側面（q4 q7 q3 q0），正面是櫃子的另一面、不畫門。
		// dp(x, y)：門上的點，x 0 = 站在門前看的左邊、1 = 右邊，y 0 = 上、1 = 下
		auto dp = [&](double x, double y) {
			if(left) return lerp(lerp(q[7], q[4], x), lerp(q[3], q[0], x), y); // 側面：靠玩家那邊（西）是門的左邊
			return fp(x, y);
		};
		if(flag(GameFlag::shelf_safe_open)) {
			draw_face(dp(0.06, 0.1), dp(0.94, 0.1), dp(0.94, 0.92), dp(0.06, 0.92), al_map_rgb(30, 31, 34), edge, 0, 1);
			draw_face(dp(0.16, 0.2), dp(0.84, 0.2), dp(0.84, 0.8), dp(0.16, 0.8), al_map_rgb(80, 82, 87), al_map_rgb(80, 82, 87), 0, 1); // 後面的板子
			if(!left && !flag(GameFlag::safe_key_taken)) { // 裡面的金色鑰匙（房間裡畫成一小條金色）
				const Point a = dp(0.3, 0.74), b = dp(0.7, 0.74);
				const float r = std::max(1.5f, static_cast<float>((b.x - a.x) * 0.1));
				al_draw_line(a.x + r, a.y, b.x, b.y, al_map_rgb(215, 178, 72), std::max(1.5f, r * 0.6f));
				al_draw_filled_circle(a.x + r, a.y, r, al_map_rgb(215, 178, 72));
			}
		} else {
			draw_face(dp(0.06, 0.1), dp(0.94, 0.1), dp(0.94, 0.92), dp(0.06, 0.92), left ? al_map_rgb(148, 150, 156) : al_map_rgb(178, 180, 186), edge, 0, 1); // 門縫
			// 鎖面（使用者 2026-12-18 草圖 IMG_0222）：三個方形凹洞（跟特寫一樣每個 0.22 門寬）+ 右邊一顆小星星
			for(int i = 0; i < 3; ++i) { // 每個洞 0.22 門寬，跟紅色架子上的方塊差不多大
				const double hx = 0.07 + i * 0.26;
				draw_face(dp(hx, 0.39), dp(hx + 0.22, 0.39), dp(hx + 0.22, 0.63), dp(hx, 0.63), al_map_rgb(95, 97, 103), edge, 0, 1);
				draw_face(dp(hx + 0.045, 0.435), dp(hx + 0.175, 0.435), dp(hx + 0.175, 0.585), dp(hx + 0.045, 0.585), al_map_rgb(45, 47, 52), al_map_rgb(45, 47, 52), 0, 1);
				if(flag(std::string("safe_hole_") + char('0' + i))) // 洞裡放了數字方塊（RoomSetup 的 ShelfSafeCloseup 設的）
					draw_face(dp(hx + 0.015, 0.405), dp(hx + 0.205, 0.405), dp(hx + 0.205, 0.615), dp(hx + 0.015, 0.615), al_map_rgb(150, 200, 250), al_map_rgb(60, 120, 210), 0, 1);
			}
			const Point sc = dp(0.9, 0.51);
			const double sr = std::max(1.5, std::abs(dp(1, 0.5).x - dp(0, 0.5).x) * 0.045);
			for(int i = 0; i < 5; ++i) { // 小星星：五個三角形
				const double a = -ALLEGRO_PI / 2 + i * 2 * ALLEGRO_PI / 5, b1 = a - ALLEGRO_PI / 5, b2 = a + ALLEGRO_PI / 5;
				al_draw_filled_triangle(sc.x + sr * std::cos(a), sc.y + sr * std::sin(a), sc.x + sr * 0.42 * std::cos(b1), sc.y + sr * 0.42 * std::sin(b1),
					sc.x + sr * 0.42 * std::cos(b2), sc.y + sr * 0.42 * std::sin(b2), al_map_rgb(60, 60, 68));
				al_draw_filled_triangle(sc.x, sc.y, sc.x + sr * 0.42 * std::cos(b1), sc.y + sr * 0.42 * std::sin(b1), sc.x + sr * 0.42 * std::cos(b2), sc.y + sr * 0.42 * std::sin(b2), al_map_rgb(60, 60, 68));
			}
		}
	}
	const int cube_id = left ? v->rubik_left : v->rubik_right; // 1 或 2，0 表示這邊沒有魔方
	if(cube_id == 0) return;
	// 電池座：深灰色的小盒子，放一顆電池。第 1 面疊在方塊頂上（凹槽在頂面），第 2 面在方塊旁邊（凹槽在正面）
	auto draw_holder = [&]() {
		Point q[8];
		shelf_box_corners(left, holder_box_for(left), q);
		const ALLEGRO_COLOR body = al_map_rgb(70, 70, 75), top = al_map_rgb(105, 105, 110), side = al_map_rgb(50, 50, 55);
		draw_face(q[7], q[6], q[5], q[4], top, black, 0);
		draw_face(q[7], q[6], q[2], q[3], body, black, 0);
		draw_face(q[4], q[7], q[3], q[0], side, black, 0);
		if(left) {
			// 單顆電池座的凹槽、彈簧、接點（和特寫共用 draw_battery_slot）
			// 正面的範圍：左邊層架時外側在左邊，q[2] 會在 q[3] 左邊，所以取 min / max
			draw_battery_slot(std::min(q[2].x, q[3].x), q[7].y, std::max(q[2].x, q[3].x), q[3].y);
			if(flag(GameFlag::battery1))
				draw_battery_in_slot(std::min(q[2].x, q[3].x), q[7].y, std::max(q[2].x, q[3].x), q[3].y);
		} else {
			// 凹槽：頂面四個角往中間縮，畫成一個小一點的黑色四邊形
			const double cx = (q[4].x + q[5].x + q[6].x + q[7].x) / 4, cy = (q[4].y + q[5].y + q[6].y + q[7].y) / 4;
			auto inset = [&](const Point &pt) { return Point(cx + (pt.x - cx) * 0.6, cy + (pt.y - cy) * 0.6); };
			draw_face(inset(q[4]), inset(q[5]), inset(q[6]), inset(q[7]), al_map_rgb(25, 25, 25), al_map_rgb(150, 150, 155), 0);
			// 放了電池：凹槽裡看到躺著的藍色電池
			if(flag(GameFlag::battery1)) {
				auto inset2 = [&](const Point &pt) { return Point(cx + (pt.x - cx) * 0.5, cy + (pt.y - cy) * 0.5); };
				draw_face(inset2(q[4]), inset2(q[5]), inset2(q[6]), inset2(q[7]), al_map_rgb(40, 70, 160), al_map_rgb(20, 20, 20), 0, 1);
			}
		}
	};
	// 第 2 面：電池座在方塊後面一點，先畫它再畫方塊；第 1 面：電池座疊在方塊上，方塊畫完再畫它
	// 第一顆：第 2 面的電池座在方塊後面一點，先畫它再畫方塊
	if(cube_id == 1 && left) draw_holder();
	// 魔方的顏色和雷射口（頂面都是白色）：
	//   第一顆（隔間一東北角）：發射雷射的藍色面朝西（右邊層架時是內側面，左邊層架時是正面），另一面紅色
	//   第二顆（隔間二東南角）：朝西（背對第 6 面）是綠色、朝北（背對第 7 面）是紅色，兩面正中間都有雷射口
	//     朝東看（第 6 面，右邊層架）：正面綠、內側面紅；朝南看（第 7 面，左邊層架）：正面紅、內側面綠
	shelf_box_corners(left, rubik_box, p);
	const ALLEGRO_COLOR red = al_map_rgb(215, 40, 40), blue = al_map_rgb(40, 90, 210), green = al_map_rgb(40, 170, 70);
	const ALLEGRO_COLOR white = al_map_rgb(245, 245, 245);
	ALLEGRO_COLOR front_color, inner_color;
	bool hole_front, hole_inner;
	if(cube_id == 1) {
		front_color = left ? blue : red; inner_color = left ? red : blue;
		hole_front = left; hole_inner = !left;
	} else {
		front_color = left ? red : green; inner_color = left ? green : red;
		hole_front = hole_inner = true;
	}
	draw_face(p[7], p[6], p[5], p[4], white, black, 3);       // 頂面
	draw_face(p[7], p[6], p[2], p[3], front_color, black, 3); // 正面（朝玩家）
	draw_face(p[4], p[7], p[3], p[0], inner_color, black, 3); // 內側面（朝房間中間）
	// 雷射口：取那一面四個角的中心，大小跟著那面在畫面上的寬高（側面看起來比較窄，洞也會變扁）
	auto draw_hole = [](const Point &a, const Point &b, const Point &c, const Point &d) {
		const Point *q[4] = {&a, &b, &c, &d};
		double cx = 0, cy = 0, x1 = a.x, x2 = a.x, y1 = a.y, y2 = a.y;
		for(const Point *pt : q) {
			cx += pt->x / 4; cy += pt->y / 4;
			x1 = std::min(x1, pt->x); x2 = std::max(x2, pt->x); y1 = std::min(y1, pt->y); y2 = std::max(y2, pt->y);
		}
		const double rx = std::max(1.5, (x2 - x1) * 0.11), ry = std::max(1.5, (y2 - y1) * 0.11);
		al_draw_filled_ellipse(cx, cy, rx, ry, al_map_rgb(10, 10, 10));
	};
	if(hole_front) draw_hole(p[7], p[6], p[2], p[3]);
	if(hole_inner) draw_hole(p[4], p[7], p[3], p[0]);
	// 第一顆：第 1 面的電池座疊在方塊上，方塊畫完再畫它
	if(cube_id == 1 && !left) draw_holder();
	// 第二顆：從牆上的電池座拉一條電線到魔方頂面（離電池座最近的那個角）
	if(cube_id == 2) {
		const bool on_front = !left;                      // 右邊層架 = 朝東看，電池座在正面牆；左邊層架 = 朝南看，在左側牆
		if(on_front ? v->wall_holder_front_right : v->wall_holder_side_left) {
			Point q[4];
			wall_holder_corners(on_front, q);
			const Point start((q[2].x + q[3].x) / 2, (q[2].y + q[3].y) / 2); // 電池座底部中間
			Point end = p[4];
			for(int k = 5; k < 8; ++k)
				if(Point::dist2(p[k], start) < Point::dist2(end, start)) end = p[k];
			const double sag = std::abs(end.x - start.x) * 0.25 + 8; // 電線往下垂一點
			float pts[8] = {static_cast<float>(start.x), static_cast<float>(start.y),
				static_cast<float>(start.x), static_cast<float>(start.y + sag),
				static_cast<float>(end.x), static_cast<float>(end.y + sag * 0.3),
				static_cast<float>(end.x), static_cast<float>(end.y)};
			al_draw_spline(pts, black, 2);
		}
	}
}

// 壁紙材質（使用者 2026-12-18 要求所有牆和天花板都鋪壁紙）：把原圖重複鋪成一張夠大的圖（6 x 2 張），
// 貼到斜的側牆、天花板時材質座標才不會超出範圍；開 mipmap，側牆縮得很小的地方才不會閃
static ALLEGRO_BITMAP *
wallpaper_texture(ALLEGRO_BITMAP *tile, int &tw, int &th) {
	static ALLEGRO_BITMAP *tex = nullptr;
	static ALLEGRO_BITMAP *from = nullptr;
	tw = al_get_bitmap_width(tile), th = al_get_bitmap_height(tile);
	if(tex && from == tile) return tex;
	if(tex) al_destroy_bitmap(tex);
	const int old_flags = al_get_new_bitmap_flags();
	al_set_new_bitmap_flags(ALLEGRO_MIN_LINEAR | ALLEGRO_MAG_LINEAR | ALLEGRO_MIPMAP);
	tex = al_create_bitmap(tw * 6, th * 2);
	al_set_new_bitmap_flags(old_flags);
	from = tile;
	if(!tex) return nullptr;
	ALLEGRO_BITMAP *old_target = al_get_target_bitmap();
	ALLEGRO_TRANSFORM old_t, t;
	al_copy_transform(&old_t, al_get_current_transform());
	al_set_target_bitmap(tex);
	al_identity_transform(&t);
	al_use_transform(&t);
	for(int j = 0; j < 2; ++j)
		for(int i = 0; i < 6; ++i) al_draw_bitmap(tile, i * tw, j * th, 0);
	al_set_target_bitmap(old_target);
	al_use_transform(&old_t);
	return tex;
}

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
	// 天花板、地板：梯形 = 兩個三角形。有壁紙時地板鋪淺紅色地毯（使用者 2026-12-18 要求）
	draw_quad({0, 0, static_cast<float>(W), 0, static_cast<float>(f.x2), static_cast<float>(f.y1),
		static_cast<float>(f.x1), static_cast<float>(f.y1)}, ceiling, line, 0);
	draw_quad({static_cast<float>(f.x1), static_cast<float>(f.y2), static_cast<float>(f.x2), static_cast<float>(f.y2),
		static_cast<float>(W), static_cast<float>(H), 0, static_cast<float>(H)},
		v.wallpaper_path.empty() ? floor : al_map_rgb(226, 142, 140), line, 0);
	// 壁紙（使用者 2026-12-18 要求所有牆和天花板都鋪滿）：正面牆、兩邊側牆、天花板都貼同一張圖，照透視縮放。
	// 材質座標用「正面牆上的像素」當單位（正面牆上壁紙是原尺寸）；往玩家這邊的深度照透視換算：
	// 畫面上 t 這個深度的縮放是 k(t)（正面牆 = 1、畫面邊緣 = K），真正的深度 d(t) = Z (1 - 1 / k(t))，
	// Z 取讓整面側牆大約 300 像素深（太深的話側牆上的花紋會擠成一條條）。沿深度切成很多細條畫，每條裡面線性內插就不會歪
	if(!v.wallpaper_path.empty()) {
		ALLEGRO_BITMAP *tile = ImageCenter::get_instance()->get(v.wallpaper_path);
		int tw = 0, th = 0;
		ALLEGRO_BITMAP *tex = tile ? wallpaper_texture(tile, tw, th) : nullptr;
		if(tex) {
			const double Wf = f.x2 - f.x1, Hf = f.y2 - f.y1, K = W / Wf;
			const double Z = 300 / (1 - 1 / K);
			auto depth = [&](double t) { return Z * (1 - 1 / (1 + t * (K - 1))); };
			const double U0 = 2.0 * tw;                     // 正面牆的左邊在材質的這裡（左側牆往左接過去）
			const ALLEGRO_COLOR c_front = al_map_rgb(255, 255, 255), c_side = al_map_rgb(226, 226, 226), c_ceil = al_map_rgb(205, 205, 205);
			std::vector<ALLEGRO_VERTEX> vs;
			auto vert = [&](double t, double u, double h, double tu, double tv, ALLEGRO_COLOR c) {
				const Point p = room_point(t, u, h);
				vs.push_back({static_cast<float>(p.x), static_cast<float>(p.y), 0, static_cast<float>(tu), static_cast<float>(tv), c});
			};
			// 一個四邊形 = 兩個三角形（a b c d 依序繞一圈）
			auto quad = [&](auto a, auto b, auto c, auto d) { a(); b(); c(); a(); c(); d(); };
			// 正面牆
			quad([&] { vert(0, 0, 1, U0, 0, c_front); }, [&] { vert(0, 1, 1, U0 + Wf, 0, c_front); },
				[&] { vert(0, 1, 0, U0 + Wf, Hf, c_front); }, [&] { vert(0, 0, 0, U0, Hf, c_front); });
			const int N = 48;
			for(int i = 0; i < N; ++i) {
				const double t1 = (double)i / N, t2 = (double)(i + 1) / N, d1 = depth(t1), d2 = depth(t2);
				// 左側牆（往左接著正面牆的花紋）、右側牆（往右接）
				quad([&] { vert(t1, 0, 1, U0 - d1, 0, c_side); }, [&] { vert(t2, 0, 1, U0 - d2, 0, c_side); },
					[&] { vert(t2, 0, 0, U0 - d2, Hf, c_side); }, [&] { vert(t1, 0, 0, U0 - d1, Hf, c_side); });
				quad([&] { vert(t1, 1, 1, U0 + Wf + d1, 0, c_side); }, [&] { vert(t2, 1, 1, U0 + Wf + d2, 0, c_side); },
					[&] { vert(t2, 1, 0, U0 + Wf + d2, Hf, c_side); }, [&] { vert(t1, 1, 0, U0 + Wf + d1, Hf, c_side); });
				// 天花板
				quad([&] { vert(t1, 0, 1, U0, d1, c_ceil); }, [&] { vert(t1, 1, 1, U0 + Wf, d1, c_ceil); },
					[&] { vert(t2, 1, 1, U0 + Wf, d2, c_ceil); }, [&] { vert(t2, 0, 1, U0, d2, c_ceil); });
			}
			al_draw_prim(vs.data(), nullptr, tex, 0, (int)vs.size(), ALLEGRO_PRIM_TRIANGLE_LIST);
		}
	}
	// 線條：正面牆的四邊、天花板和地板的四條斜線
	al_draw_rectangle(f.x1, f.y1, f.x2, f.y2, line, 4);
	al_draw_line(f.x1, f.y1, 0, 0, line, 4);
	al_draw_line(f.x2, f.y1, W, 0, line, 4);
	al_draw_line(f.x1, f.y2, 0, H, line, 4);
	al_draw_line(f.x2, f.y2, W, H, line, 4);
	// 背景裝飾畫在框線後面，像沙發這種靠牆放在地上的東西才會蓋住牆和地板的交界線
	if(v.wall_decor) v.wall_decor(f);

	// 房間裡的一個點：t = 深度（0 在正面牆、1 在畫面邊緣），u = 左右（0 左牆、1 右牆），h = 高度（0 地板、1 天花板）
	auto room_pt = [&](double t, double u, double h, std::vector<float> &out) {
		const Point p = room_point(t, u, h);
		out.push_back(static_cast<float>(p.x));
		out.push_back(static_cast<float>(p.y));
	};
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
		// 層架上的東西（魔術方塊、電池座）：畫在木板上面、前面兩根柱子後面
		draw_shelf_items(left);
		// 前面兩根柱子
		post(sd, u_in, 7); post(sd, u_out, 7);
	};
	// 牆上的電池座（第二顆魔方用）：掛在牆上，在層架後面，所以先畫
	if(v.wall_holder_front_right) draw_wall_holder(true);
	if(v.wall_holder_side_left) draw_wall_holder(false);
	if(v.shelf_left) draw_shelf(true);
	if(v.shelf_right) draw_shelf(false);

	// 【開發用，之後要刪掉】灰色參考線：層架 5 層木板高度的等高線（正面牆和兩側牆）＋正面牆正中間的垂直線，方便對齊其他物件
	// 使用者 2026-12-18 要求暫時關掉：要對齊東西時把 show_dev_guides 改回 true
	constexpr bool show_dev_guides = false;
	if(show_dev_guides) {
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
		// 紅色參考線：魔術方塊雷射口（藍色面正中間）的高度，畫成一圈等高線（左側牆、正面牆、右側牆），每個視角都有
		{
			const double h = shelf_board_height(rubik_box.level) + rubik_box.base + rubik_box.height / 2;
			std::vector<float> p;
			room_pt(1, 0, h, p); room_pt(0, 0, h, p); room_pt(0, 1, h, p); room_pt(1, 1, h, p);
			const ALLEGRO_COLOR laser_guide = al_map_rgb(230, 30, 30);
			al_draw_line(p[0], p[1], p[2], p[3], laser_guide, 2);
			al_draw_line(p[2], p[3], p[4], p[5], laser_guide, 2);
			al_draw_line(p[4], p[5], p[6], p[7], laser_guide, 2);
		}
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
	if(m.x < scene_w && !popup) // 跳出式特寫打開時，後面的熱點不算被指到
		for(auto it = v->hotspots.rbegin(); it != v->hotspots.rend(); ++it)
			if(it->enabled && m.overlap(it->area)) { hovered = &*it; break; }
	for(const Hotspot &h : v->hotspots)
		if(h.enabled) draw_hotspot(*v, h, &h == hovered);

	// 雷射：畫在房間的東西上面（光束在牆前面，會擋住牆上的數字板）
	draw_lasers(*v);

	// 放大特寫：在場景中間的框裡把同一群組的熱點放大畫出來
	if(popup) popup->draw(Rectangle(0, 0, W, H));

	// 返回按鈕（特寫視角才有；左右轉向按鈕在右側欄）
	if(v->is_closeup) draw_arrow_button(btn_back, 2, m.overlap(btn_back));

	// 左上角：視角名稱；下方：滑鼠指到的熱點名稱
	// 左上角的視角名稱：牆和天花板貼了深色壁紙後看不清楚，有壁紙時改成白字加一點陰影（使用者 2026-12-18 改壁紙時順便調整）
	// 使用者 2026-12-19 要求把左上角的字拿掉；要再顯示，把 show_view_title 改回 true
	constexpr bool show_view_title = false;
	if(show_view_title) {
		if(!v->wallpaper_path.empty() && !v->is_closeup) {
			al_draw_text(FC->caviar_dreams[FontSize::MEDIUM], al_map_rgba(0, 0, 0, 160), 13, 11, 0, v->title.c_str());
			al_draw_text(FC->caviar_dreams[FontSize::MEDIUM], al_map_rgb(245, 235, 220), 12, 10, 0, v->title.c_str());
		} else
			al_draw_text(FC->caviar_dreams[FontSize::MEDIUM], al_map_rgb(60, 60, 60), 12, 10, 0, v->title.c_str());
	}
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
 * @brief 畫一個熱點（填色、立體箱子、格線、字、滑鼠移上去的框）。
 */
void
ViewManager::draw_hotspot(const View &view, const Hotspot &h, bool is_hover, bool skip_text) {
	FontCenter *FC = FontCenter::get_instance();
	const View *v = &view;
	const Rectangle &a = h.area;
	if(h.invisible) {
		if(is_hover || debug_mode)
			al_draw_rectangle(a.x1, a.y1, a.x2, a.y2, is_hover ? al_map_rgb(230, 140, 0) : al_map_rgb(120, 120, 120), is_hover ? 3 : 1);
		return;
	}
	if(h.painter) {
		h.painter(a);
		if(is_hover || debug_mode)
			al_draw_rectangle(a.x1, a.y1, a.x2, a.y2, is_hover ? al_map_rgb(230, 140, 0) : al_map_rgb(120, 120, 120), is_hover ? 3 : 1);
		return;
	}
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
	if(v->image_path.empty() && !h.text.empty() && !h.rotated && !skip_text) {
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

void
ViewManager::add_popup(const std::string &id, std::unique_ptr<Closeup> p) {
	popups[id] = std::move(p);
}

void
ViewManager::open_popup(const std::string &id) {
	auto it = popups.find(id);
	GAME_ASSERT(it != popups.end(), "popup not found: %s (call add_popup first)", id.c_str());
	close_popup();
	popup = it->second.get();
	popup->on_open();
}

/**
 * @brief 把 view_id 視角裡 zoom == group 的熱點放大畫在 panel 框裡（框本身由 Closeup 畫）。
 * @details 先算出群組所有熱點（含立體箱子的側面、頂面）合起來的範圍，再用 Allegro 的 transform 縮放、
 * 移到框的正中間，用跟平常一樣的 draw_hotspot() 畫，所以外觀跟房間裡的一模一樣，只是變大。
 * 格子上的字另外用大字型直接畫，避免把小字放大後變糊。
 */
bool
ViewManager::hotspot_group_scale(const std::string &view_id, const std::string &zoom_group, const Rectangle &panel,
	double &cx, double &cy, double &s) const {
	auto vit = views.find(view_id);
	GAME_ASSERT(vit != views.end(), "view not found: %s", view_id.c_str());
	const View &v = vit->second;
	// 群組的範圍
	bool found = false;
	double x1 = 0, y1 = 0, x2 = 0, y2 = 0;
	for(const Hotspot &h : v.hotspots) {
		if(!h.enabled || h.zoom != zoom_group) continue;
		double a1 = h.area.x1, b1 = h.area.y1, a2 = h.area.x2, b2 = h.area.y2;
		if(h.has_color && h.depth > 0) { a1 -= h.depth; a2 += h.depth; b1 -= h.depth * 1.4; }
		if(!found) { x1 = a1; y1 = b1; x2 = a2; y2 = b2; found = true; }
		else { x1 = std::min(x1, a1); y1 = std::min(y1, b1); x2 = std::max(x2, a2); y2 = std::max(y2, b2); }
	}
	if(!found) return false;
	const double pw = panel.x2 - panel.x1, ph = panel.y2 - panel.y1;
	// 縮放：群組範圍放進框裡，上下左右各留一點空白
	const double pad = 30;
	s = std::min((pw - 2 * pad) / (x2 - x1), (ph - 2 * pad) / (y2 - y1));
	cx = (x1 + x2) / 2; cy = (y1 + y2) / 2;
	return true;
}

Point
ViewManager::hotspot_group_to_scene(const std::string &view_id, const std::string &zoom_group, const Rectangle &panel, const Point &m) const {
	double cx, cy, s;
	if(!hotspot_group_scale(view_id, zoom_group, panel, cx, cy, s)) return Point(-1, -1);
	const double pcx = (panel.x1 + panel.x2) / 2, pcy = (panel.y1 + panel.y2) / 2;
	return Point(cx + (m.x - pcx) / s, cy + (m.y - pcy) / s);
}

void
ViewManager::draw_hotspot_group(const std::string &view_id, const std::string &zoom_group, const Rectangle &panel) {
	const View *vp = get_view(view_id);
	GAME_ASSERT(vp != nullptr, "view not found: %s", view_id.c_str());
	const View &v = *vp;
	double cx, cy, s;
	if(!hotspot_group_scale(view_id, zoom_group, panel, cx, cy, s)) return;
	const double pcx = (panel.x1 + panel.x2) / 2, pcy = (panel.y1 + panel.y2) / 2;
	ALLEGRO_TRANSFORM T, old;
	al_copy_transform(&old, al_get_current_transform());
	al_identity_transform(&T);
	al_translate_transform(&T, -cx, -cy);
	al_scale_transform(&T, s, s);
	al_translate_transform(&T, pcx, pcy);
	al_compose_transform(&T, &old);
	al_use_transform(&T);
	for(const Hotspot &h : v.hotspots)
		if(h.enabled && h.zoom == zoom_group) draw_hotspot(v, h, false, true);
	al_use_transform(&old);
	// 格子上的字：用放大後的字級重新載入一次字型（只有第一次會載入）
	const int size = static_cast<int>(FontSize::LARGE * s);
	if(!zoom_font || zoom_font_size != size) {
		if(zoom_font) al_destroy_font(zoom_font);
		zoom_font = al_load_ttf_font("./assets/font/Caviar_Dreams_Bold.ttf", size, 0);
		GAME_ASSERT(zoom_font != nullptr, "cannot load zoom font for ViewManager.");
		zoom_font_size = size;
	}
	if(!v.image_path.empty()) return;
	for(const Hotspot &h : v.hotspots) {
		if(!h.enabled || h.zoom != zoom_group || h.text.empty() || h.rotated) continue;
		const double tx = pcx + (h.area.center_x() - cx) * s, ty = pcy + (h.area.center_y() - cy) * s;
		al_draw_text(zoom_font, al_map_rgb(60, 60, 60), tx, ty - al_get_font_line_height(zoom_font) / 2.,
			ALLEGRO_ALIGN_CENTRE, h.text.c_str());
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

	// 遊戲時間：倒數計時（長度是 time_limit_sec），剩最後一分鐘變紅色
	int sec = seconds_left();
	al_draw_textf(FC->courier_new[FontSize::LARGE], sec <= 60 ? al_map_rgb(230, 60, 60) : text, (scene_w + W) / 2., 85, ALLEGRO_ALIGN_CENTRE,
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

int
ViewManager::seconds_left() const {
	const int left = time_limit_sec - static_cast<int>(play_frames / DataCenter::get_instance()->FPS);
	return left > 0 ? left : 0;
}
