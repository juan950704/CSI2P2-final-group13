#include "ViewManager.h"
#include "../data/DataCenter.h"
#include "../data/ImageCenter.h"
#include "../data/FontCenter.h"
#include "../Utils.h"
#include <allegro5/allegro_primitives.h>
#include <allegro5/allegro_font.h>
#include <allegro5/allegro_ttf.h>

namespace ViewSetting {
	constexpr int arrow_size = 50;   // 返回按鈕的高
	constexpr int arrow_margin = 10; // 按鈕離視窗邊緣的距離
	constexpr int turn_diameter = 64; // 左右轉向圓形按鈕的直徑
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
		big_font = al_load_ttf_font("./assets/font/Caviar_Dreams_Bold.ttf", 200, 0);
		GAME_ASSERT(big_font != nullptr, "cannot load big font for ViewManager.");
	}
	DataCenter *DC = DataCenter::get_instance();
	const int W = DC->window_width, H = DC->window_height;
	using namespace ViewSetting;
	// 左右箭頭：畫面左右兩側中間；返回：畫面下方中間
	// 左右轉向：圓形按鈕，放在畫面最下方的左右兩角（Rectangle 只用來記錄外框）
	btn_left = Rectangle(arrow_margin, H - arrow_margin - turn_diameter, arrow_margin + turn_diameter, H - arrow_margin);
	btn_right = Rectangle(W - arrow_margin - turn_diameter, H - arrow_margin - turn_diameter, W - arrow_margin, H - arrow_margin);
	btn_back = Rectangle(W / 2 - arrow_size * 2, H - arrow_margin - arrow_size, W / 2 + arrow_size * 2, H - arrow_margin);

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
ViewManager::update() {
	DataCenter *DC = DataCenter::get_instance();
	if(DC->key_state[ALLEGRO_KEY_F1] && !DC->prev_key_state[ALLEGRO_KEY_F1])
		debug_mode = !debug_mode;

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
	if(!(DC->mouse_state[1] && !DC->prev_mouse_state[1])) return;
	const Point &m = DC->mouse;

	// 箭頭／返回按鈕優先
	if(!v->is_closeup) {
		if(in_circle(m, btn_left)) { go_to(v->left); return; }
		if(in_circle(m, btn_right)) { go_to(v->right); return; }
	} else if(m.overlap(btn_back)) {
		go_to(v->parent);
		return;
	}

	// 熱點：後加入的畫在上面，所以從後面找
	for(auto it = v->hotspots.rbegin(); it != v->hotspots.rend(); ++it) {
		if(!m.overlap(it->area)) continue;
		// 先複製一份，因為 on_click 或 go_to 之後 v 的內容可能被改變
		Hotspot h = *it;
		debug_log("<ViewManager> clicked hotspot: %s\n", h.label.c_str());
		if(h.on_click) h.on_click();
		if(!h.target.empty()) go_to(h.target);
		return;
	}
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
	const int W = DC->window_width, H = DC->window_height;
	View *v = get_view(current);
	const Point &m = DC->mouse;

	// 背景：有圖就縮放到整個視窗，沒圖就畫色塊和視角名稱
	if(!v->image_path.empty()) {
		ALLEGRO_BITMAP *bmp = IC->get(v->image_path);
		al_draw_scaled_bitmap(bmp, 0, 0, al_get_bitmap_width(bmp), al_get_bitmap_height(bmp), 0, 0, W, H, 0);
	} else {
		al_draw_filled_rectangle(0, 0, W, H, v->placeholder_color);
		al_draw_text(FC->caviar_dreams[FontSize::LARGE], al_map_rgb(200, 200, 200),
			W / 2., 60, ALLEGRO_ALIGN_CENTRE, v->id.c_str());
		if(!v->wall_text.empty())
			al_draw_text(big_font, al_map_rgb(60, 60, 60),
				W / 2., H / 2. - al_get_font_line_height(big_font) / 2., ALLEGRO_ALIGN_CENTRE, v->wall_text.c_str());
	}

	// 熱點：佔位模式（沒背景圖）一律畫出框框；有圖時只有滑鼠移上去或 F1 除錯模式才畫
	const Hotspot *hovered = nullptr;
	for(auto it = v->hotspots.rbegin(); it != v->hotspots.rend(); ++it)
		if(m.overlap(it->area)) { hovered = &*it; break; }
	for(const Hotspot &h : v->hotspots) {
		const Rectangle &a = h.area;
		bool is_hover = (&h == hovered);
		if(h.has_color) {
			al_draw_filled_rectangle(a.x1, a.y1, a.x2, a.y2, h.color);
		} else if(v->image_path.empty()) {
			al_draw_filled_rectangle(a.x1, a.y1, a.x2, a.y2, al_map_rgb(230, 230, 230));
		}
		if(v->image_path.empty() && !h.has_color && !h.label.empty())
			al_draw_text(FC->caviar_dreams[FontSize::SMALL], al_map_rgb(60, 60, 60),
				a.center_x(), a.center_y() - 6, ALLEGRO_ALIGN_CENTRE, h.label.c_str());
		if(is_hover || debug_mode || (v->image_path.empty() && !h.has_color))
			al_draw_rectangle(a.x1, a.y1, a.x2, a.y2,
				is_hover ? al_map_rgb(230, 140, 0) : al_map_rgb(120, 120, 120), is_hover ? 3 : 1);
	}

	// 按鈕
	if(!v->is_closeup) {
		draw_arrow_button(btn_left, 0, in_circle(m, btn_left));
		draw_arrow_button(btn_right, 1, in_circle(m, btn_right));
	} else {
		draw_arrow_button(btn_back, 2, m.overlap(btn_back));
	}

	// 左上角：視角名稱；下方：滑鼠指到的熱點名稱
	al_draw_text(FC->caviar_dreams[FontSize::MEDIUM], al_map_rgb(60, 60, 60), 12, 10, 0, v->title.c_str());
	if(hovered && !hovered->label.empty())
		al_draw_text(FC->caviar_dreams[FontSize::MEDIUM], al_map_rgb(230, 140, 0),
			W / 2., v->is_closeup ? H - 100 : H - 50, ALLEGRO_ALIGN_CENTRE, hovered->label.c_str());

	if(debug_mode) {
		al_draw_textf(FC->courier_new[FontSize::MEDIUM], al_map_rgb(0, 140, 0), W - 12, 10, ALLEGRO_ALIGN_RIGHT,
			"(%d, %d)", (int)m.x, (int)m.y);
	}
}
