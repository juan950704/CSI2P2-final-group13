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
	if(vm.flag(GameFlag::battery1)) draw_battery_in_slot(g0.x, g0.y, g2.x, g2.y);
	holder_rect = Rectangle(g0.x, g0.y + oh.y, g2.x + oh.x, g2.y); // 點擊範圍：電池座（正面加上頂面、側面）

	// 方塊：正面是發射雷射的藍色面（有雷射口），右側紅色
	const Point f0(x0, by - S);
	draw_cube(f0, S, o, al_map_rgb(40, 90, 210), al_map_rgb(215, 40, 40), true, false);
	// 放了電池：雷射口發出藍光
	if(vm.flag(GameFlag::battery1)) {
		const double hx = f0.x + S / 2, hy = f0.y + S / 2, r = S * 0.06;
		al_draw_filled_circle(hx, hy, r * 1.9, al_map_rgba(90, 200, 245, 120));
		al_draw_filled_circle(hx, hy, r * 1.1, al_map_rgb(91, 200, 245));
		al_draw_filled_circle(hx, hy, r * 0.5, al_map_rgb(220, 245, 255));
	}
}

void
CubeCloseup::draw_cube(const Point &f0, double S, const Point &o, ALLEGRO_COLOR front, ALLEGRO_COLOR side,
	bool hole_front, bool hole_side) {
	const ALLEGRO_COLOR black = al_map_rgb(20, 20, 20), white = al_map_rgb(245, 245, 245);
	const float line = 3;
	auto add = [](const Point &a, const Point &b) { return Point(a.x + b.x, a.y + b.y); };
	// 正面四個角：左上、右上、右下、左下
	const Point f1(f0.x + S, f0.y), f2(f0.x + S, f0.y + S), f3(f0.x, f0.y + S);
	draw_face(add(f0, o), add(f1, o), f1, f0, white, black, 3, line); // 頂面
	draw_face(f1, add(f1, o), add(f2, o), f2, side, black, 3, line);  // 右側面
	draw_face(f0, f1, f2, f3, front, black, 3, line);                 // 正面
	// 雷射口：那一面正中間的黑色小洞，外面一圈暗一點的邊；側面是斜的，洞畫成扁的橢圓
	const double r = S * 0.06;
	auto rim = [](ALLEGRO_COLOR c) {
		unsigned char cr, cg, cb;
		al_unmap_rgb(c, &cr, &cg, &cb);
		return al_map_rgb(cr * 6 / 10, cg * 6 / 10, cb * 6 / 10);
	};
	if(hole_front) {
		const double hx = (f0.x + f2.x) / 2, hy = (f0.y + f2.y) / 2;
		al_draw_filled_circle(hx, hy, r * 1.35, rim(front));
		al_draw_filled_circle(hx, hy, r, al_map_rgb(10, 10, 10));
	}
	if(hole_side) {
		const double hx = f1.x + o.x / 2, hy = (f1.y + f2.y) / 2 + o.y / 2;
		const double squash = std::max(0.3, o.x / S * 1.6); // 側面在畫面上比較窄
		al_draw_filled_ellipse(hx, hy, r * 1.35 * squash, r * 1.35, rim(side));
		al_draw_filled_ellipse(hx, hy, r * squash, r, al_map_rgb(10, 10, 10));
	}
}

void
Rubik2Closeup::draw_content() {
	const Rectangle &p = panel();
	const double pw = p.x2 - p.x1, ph = p.y2 - p.y1;
	const double pcx = (p.x1 + p.x2) / 2, pcy = (p.y1 + p.y2) / 2;
	const ALLEGRO_COLOR black = al_map_rgb(20, 20, 20);
	const float line = 3;

	// 角度照第 7 面（朝南）看層架的樣子，再加一點俯視：
	// 魔方正面紅色、右側綠色，兩面正中間都有雷射口；兩格電池座掛在左上方的牆上，電線接到魔方
	const double S = std::min(ph * 0.42, pw * 0.32);
	const Point o(S * 0.3, -S * 0.4);
	const double hw = S * 0.62, hh = S * 0.85;          // 電池座板子的寬、高（兩格，比第一顆的寬）
	const Point oh(S * 0.07, -S * 0.05);                // 板子的厚度（貼在牆上，很薄）
	const double gap_x = S * 0.2;                       // 電池座右邊到魔方左邊的距離
	const double lift = S * 0.95;                       // 電池座底部比魔方底部高多少（掛在魔方上方的牆上）
	const double total_w = hw + gap_x + S + o.x;
	const double total_h = lift + hh - oh.y;
	const double gx1 = pcx - total_w / 2;               // 電池座左邊
	const double x0 = gx1 + hw + gap_x;                 // 魔方正面左邊
	const double by = pcy + total_h / 2;                // 魔方底部

	auto add = [](const Point &a, const Point &b) { return Point(a.x + b.x, a.y + b.y); };

	// 電池座（在後面的牆上，先畫）：深灰色板子，左右兩格凹槽
	const double gby = by - lift;
	const Point g0(gx1, gby - hh), g1(gx1 + hw, gby - hh), g2(gx1 + hw, gby), g3(gx1, gby);
	draw_face(add(g0, oh), add(g1, oh), g1, g0, al_map_rgb(105, 105, 110), black, 0, line); // 頂面
	draw_face(g1, add(g1, oh), add(g2, oh), g2, al_map_rgb(50, 50, 55), black, 0, line);    // 右側面
	draw_face(g0, g1, g2, g3, al_map_rgb(70, 70, 75), black, 0, line);                      // 正面
	draw_battery_slot(g0.x, g0.y, g0.x + hw / 2, g2.y);
	draw_battery_slot(g0.x + hw / 2, g0.y, g2.x, g2.y);
	if(vm.flag(GameFlag::battery2_left)) draw_battery_in_slot(g0.x, g0.y, g0.x + hw / 2, g2.y);
	if(vm.flag(GameFlag::battery2_right)) draw_battery_in_slot(g0.x + hw / 2, g0.y, g2.x, g2.y);
	holder_rect = Rectangle(g0.x, g0.y + oh.y, g2.x + oh.x, g2.y); // 點擊範圍：整個電池座（兩格一起）
	holder_split_x = g0.x + hw / 2;

	// 魔方：正面紅色、右側綠色，兩面都有雷射口
	const Point f0(x0, by - S);
	draw_cube(f0, S, o, al_map_rgb(215, 40, 40), al_map_rgb(40, 170, 70), true, true);
	// 兩格都放了電池：紅色、綠色雷射口發光
	if(vm.flag(GameFlag::battery2_left) && vm.flag(GameFlag::battery2_right)) {
		const double r = S * 0.06;
		const double hx = f0.x + S / 2, hy = f0.y + S / 2;
		al_draw_filled_circle(hx, hy, r * 1.9, al_map_rgba(255, 80, 80, 120));
		al_draw_filled_circle(hx, hy, r * 1.1, al_map_rgb(255, 40, 40));
		al_draw_filled_circle(hx, hy, r * 0.5, al_map_rgb(255, 220, 220));
		const double sx = f0.x + S + o.x / 2, sy = f0.y + S / 2 + o.y / 2, squash = std::max(0.3, o.x / S * 1.6);
		al_draw_filled_ellipse(sx, sy, r * 1.9 * squash, r * 1.9, al_map_rgba(90, 230, 120, 120));
		al_draw_filled_ellipse(sx, sy, r * 1.1 * squash, r * 1.1, al_map_rgb(60, 220, 100));
		al_draw_filled_ellipse(sx, sy, r * 0.5 * squash, r * 0.5, al_map_rgb(220, 255, 230));
	}

	// 電線：從電池座底部中間往下垂，接到魔方頂面靠左後的角
	const Point start((g2.x + g3.x) / 2, gby), end = add(f0, Point(o.x * 0.35, o.y * 0.35));
	const double sag = S * 0.35;
	float pts[8] = {static_cast<float>(start.x), static_cast<float>(start.y),
		static_cast<float>(start.x), static_cast<float>(start.y + sag),
		static_cast<float>(end.x - S * 0.15), static_cast<float>(end.y + sag * 0.2),
		static_cast<float>(end.x), static_cast<float>(end.y)};
	al_draw_spline(pts, black, 4);
}
