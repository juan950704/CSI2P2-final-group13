#include "Closeup.h"
#include "ViewManager.h"
#include <allegro5/allegro_primitives.h>
#include <algorithm>

void
Closeup::draw(const Rectangle &scene) {
	panel_area = compute_panel(scene);
	draw_frame();
	draw_content();
}

Rectangle
Closeup::compute_panel(const Rectangle &scene) const {
	const double sw = scene.x2 - scene.x1, sh = scene.y2 - scene.y1;
	const double pw = sw * 0.6, ph = sh * 0.66;
	const double x1 = scene.x1 + (sw - pw) / 2, y1 = scene.y1 + (sh - ph) / 2;
	return Rectangle(x1, y1, x1 + pw, y1 + ph);
}

void
Closeup::draw_frame() const {
	const Rectangle &p = panel();
	al_draw_filled_rounded_rectangle(p.x1, p.y1, p.x2, p.y2, 40, 40, al_map_rgb(255, 255, 255));
	al_draw_rounded_rectangle(p.x1, p.y1, p.x2, p.y2, 40, 40, al_map_rgb(0, 0, 0), 6);
}

void
HotspotGroupCloseup::draw_content() {
	vm.draw_hotspot_group(view_id, group, panel());
}

void
RubikCloseup::draw_content() {
	const Rectangle &p = panel();
	const double pw = p.x2 - p.x1, ph = p.y2 - p.y1;
	const double pcx = (p.x1 + p.x2) / 2, pcy = (p.y1 + p.y2) / 2;
	const ALLEGRO_COLOR black = al_map_rgb(20, 20, 20);
	const float line = 3;

	// 角度照第 2 面（朝東）看層架的樣子，再加一點俯視：
	// 方塊藍色發射面朝前、紅色面在右邊、頂面白色；電池座直立在方塊左後方，右邊一點被方塊擋住
	const double S = std::min(ph * 0.48, pw * 0.36);
	const Point o(S * 0.3, -S * 0.4);                   // 方塊從正面到背面的偏移（y 大一點 = 俯視，頂面看得比較多）
	const double hw = S * 0.4, hh = S * 1.15;           // 電池座正面的寬、高（比方塊高）
	const Point oh(o.x * 0.45, o.y * 0.45);             // 電池座的厚度
	const double back = 0.35;                           // 電池座比方塊往後放多少（佔方塊深度的比例）
	const double overlap = hw * 0.08;                   // 電池座正面右邊被方塊擋住的寬度（只擋一點點，凹槽要看得到）
	// 整體範圍：左邊從電池座正面開始，右邊到方塊的右後角；上面到電池座頂面，下面是方塊底部
	const double left_w = hw - overlap;                 // 電池座正面左邊到方塊正面左邊的距離
	const double total_w = left_w + S + o.x;
	const double total_h = std::max(S - o.y, hh - o.y * back - oh.y);
	const double x0 = pcx - total_w / 2 + left_w;       // 方塊正面左邊
	const double by = pcy + total_h / 2;                // 方塊底部

	auto add = [](const Point &a, const Point &b) { return Point(a.x + b.x, a.y + b.y); };

	// 先畫電池座（在後面），再畫方塊蓋住它的右邊
	const double gx1 = x0 - left_w, gby = by + o.y * back; // 往後放 = 底部比方塊高一點
	const Point g0(gx1, gby - hh), g1(gx1 + hw, gby - hh), g2(gx1 + hw, gby), g3(gx1, gby);
	draw_face(add(g0, oh), add(g1, oh), g1, g0, al_map_rgb(105, 105, 110), black, 0, line); // 頂面
	draw_face(g1, add(g1, oh), add(g2, oh), g2, al_map_rgb(50, 50, 55), black, 0, line);    // 右側面
	draw_face(g0, g1, g2, g3, al_map_rgb(70, 70, 75), black, 0, line);                      // 正面
	draw_battery_slot(g0.x, g0.y, g2.x, g2.y);

	// 方塊正面四個角：左上、右上、右下、左下
	const Point f0(x0, by - S), f1(x0 + S, by - S), f2(x0 + S, by), f3(x0, by);
	const ALLEGRO_COLOR red = al_map_rgb(215, 40, 40), blue = al_map_rgb(40, 90, 210), white = al_map_rgb(245, 245, 245);
	draw_face(add(f0, o), add(f1, o), f1, f0, white, black, 3, line); // 頂面
	draw_face(f1, add(f1, o), add(f2, o), f2, red, black, 3, line);   // 右側面
	draw_face(f0, f1, f2, f3, blue, black, 3, line);                  // 正面：發射雷射的藍色面
	// 雷射口：藍色面正中間的黑色小洞，外面一圈暗一點的邊
	const double hx = (f0.x + f2.x) / 2, hy = (f0.y + f2.y) / 2, r = S * 0.06;
	al_draw_filled_circle(hx, hy, r * 1.35, al_map_rgb(25, 50, 120));
	al_draw_filled_circle(hx, hy, r, al_map_rgb(10, 10, 10));
}
