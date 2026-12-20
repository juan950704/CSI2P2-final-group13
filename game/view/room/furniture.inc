// 房間裡的立體家具：投影用的 RoomProjection、沙發、層架、電腦桌、書桌、873 密碼箱、雷射箱、置物板、櫃子、抽屜櫃。
// 這個檔案只給 view/RoomSetup.cpp include（拆檔：2026-12-19，使用者要求整理程式碼），不要單獨編譯或在別的地方 include：
// 裡面用到的東西（PS、make_hotspot、RoomProjection……）都定義在 RoomSetup.cpp 或排在它前面的 .inc 裡，順序不能換。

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

static void draw_scaled_text(float x, float y, float h, ALLEGRO_COLOR color, const char *text); // 定義在下面

/**
 * @brief 第 6 面牆正中央靠牆放的一張皮沙發（使用者 2026-12-18 要求，當背景、不能點）：深咖啡色皮革、拉扣（椅背上一格格的釦子和菱形摺痕），
 * 兩邊是捲起來的扶手，椅墊兩塊，底下四支短木腳。椅背頂端的高度 = 層架從下數第三片木板（第二格的頂），扶手和椅墊照比例。
 */
static constexpr double sofa_u1 = 0.31, sofa_u2 = 0.69, sofa_t = 0.72;         // 左右範圍、往玩家這邊的深度（使用者 2026-12-18 要求椅墊和扶手再出來，0.2 → 0.36 → 0.72）
static constexpr double sofa_back_h = 0.03 + (2.0 / 3.0 - 0.03) * 2 / 4;        // 椅背頂：層架第三片木板
static constexpr double sofa_arm_h = 0.25, sofa_seat_h = 0.165, sofa_leg_h = 0.03;
static void
draw_sofa(const RoomProjection &R) {
	const ALLEGRO_COLOR leather = al_map_rgb(122, 60, 36), top = al_map_rgb(152, 82, 50), dark = al_map_rgb(88, 42, 25);
	const ALLEGRO_COLOR line = al_map_rgb(52, 24, 14), button = al_map_rgb(58, 27, 15), shine = al_map_rgba(60, 54, 49, 60); // 半透明的淡色反光（allegro 是預乘 alpha，顏色要先乘上 alpha）
	const double u1 = sofa_u1, u2 = sofa_u2, aw = 0.045, tb = 0.055, tf = sofa_t; // aw：扶手寬，tb：椅背厚
	auto fq = [&](double t, double ua, double ub, double h1, double h2, ALLEGRO_COLOR c) { draw_quad(R.front_quad(t, ua, ub, h1, h2), c, line, 1.5f); };
	auto tq = [&](double ta, double tz, double ua, double ub, double h, ALLEGRO_COLOR c) { draw_quad(R.floor_quad(ta, tz, ua, ub, h), c, line, 1.5f); };
	// 椅背：頂面、正面，正面上兩排拉扣和菱形摺痕，頂端一道反光
	tq(0, tb, u1 + aw * 0.5, u2 - aw * 0.5, sofa_back_h, top);
	fq(tb, u1 + aw * 0.5, u2 - aw * 0.5, sofa_seat_h, sofa_back_h, leather);
	{
		const int cols = 8;
		const double rows[2] = {sofa_seat_h + (sofa_back_h - sofa_seat_h) * 0.4, sofa_seat_h + (sofa_back_h - sofa_seat_h) * 0.75};
		for(int r = 0; r < 2; ++r)
			for(int c = 0; c <= cols; ++c) {
				const double u = u1 + aw + (u2 - u1 - 2 * aw) * (c + (r == 0 ? 0.5 : 0)) / cols;
				if(u > u2 - aw) continue;
				float x, y;
				R.at(tb, u, rows[r], x, y);
				// 往上下相鄰的釦子畫摺痕（菱形）
				for(int d = -1; d <= 1; d += 2) {
					const double un = u + d * (u2 - u1 - 2 * aw) * 0.5 / cols;
					if(un < u1 + aw || un > u2 - aw) continue;
					float x2, y2;
					R.at(tb, un, rows[1 - r], x2, y2);
					al_draw_line(x, y, x2, y2, dark, 1.2f);
				}
				al_draw_filled_circle(x, y, 2.6f, button);
				al_draw_filled_circle(x - 0.6f, y - 0.6f, 0.9f, al_map_rgba(90, 77, 70, 90));
			}
		float ax, ay, bx, by;
		R.at(tb, u1 + aw, sofa_back_h - 0.012, ax, ay);
		R.at(tb, u2 - aw, sofa_back_h - 0.012, bx, by);
		al_draw_line(ax, ay, bx, by, shine, 3);
	}
	// 底座的正面（比較暗）、兩塊椅墊（頂面 + 正面）
	fq(tf - 0.01, u1 + aw, u2 - aw, sofa_leg_h + 0.005, sofa_seat_h - 0.065, dark);
	const double mid = (u1 + u2) / 2;
	for(int k = 0; k < 2; ++k) {
		const double ua = k == 0 ? u1 + aw : mid, ub = k == 0 ? mid : u2 - aw;
		tq(tb, tf - 0.012, ua, ub, sofa_seat_h, top);
		fq(tf - 0.012, ua, ub, sofa_seat_h - 0.065, sofa_seat_h, leather);
		float x1, y1, x2, y2;
		R.at(tb + 0.02, ua + 0.015, sofa_seat_h, x1, y1);
		R.at(tb + 0.02, ub - 0.015, sofa_seat_h, x2, y2);
		al_draw_line(x1, y1 + 3, x2, y2 + 3, shine, 3); // 椅墊上的反光
	}
	// 兩邊的扶手：頂面、朝房間中間那面、正面（上面捲起來，畫一個圓弧的捲邊）
	for(int side = 0; side < 2; ++side) {
		const double ua = side == 0 ? u1 : u2 - aw, ub = side == 0 ? u1 + aw : u2, u_in = side == 0 ? ub : ua;
		tq(0, tf, ua, ub, sofa_arm_h, top);
		std::vector<float> in(8);
		R.at(tb, u_in, sofa_arm_h, in[0], in[1]); R.at(tf, u_in, sofa_arm_h, in[2], in[3]);
		R.at(tf, u_in, sofa_seat_h, in[4], in[5]); R.at(tb, u_in, sofa_seat_h, in[6], in[7]);
		draw_quad(in, dark, line, 1.5f);
		fq(tf, ua, ub, sofa_leg_h, sofa_arm_h, leather);
		float cx, cy, ex, ey;
		R.at(tf, (ua + ub) / 2, sofa_arm_h - 0.035, cx, cy);
		R.at(tf, ub, sofa_arm_h - 0.035, ex, ey);
		const float rr = (ex - cx) * 0.8f;
		al_draw_filled_circle(cx, cy, rr, top);
		al_draw_circle(cx, cy, rr, line, 1.5f);
		al_draw_arc(cx, cy, rr * 0.55f, -ALLEGRO_PI * 0.2f, ALLEGRO_PI * 1.4f, dark, 1.3f); // 捲邊的漩渦
		al_draw_filled_circle(cx, cy, 1.8f, button);
	}
	// 前面兩支短木腳
	for(double u : {u1 + 0.012, u2 - 0.022}) {
		std::vector<float> q = R.front_quad(tf, u, u + 0.01, 0, sofa_leg_h);
		draw_quad(q, al_map_rgb(70, 45, 28), line, 1);
	}
}

// 第 1 面（R1_N）魔方陣櫃子正下方的開放式架子（使用者 2026-12-18 草圖 IMG_0221；同一天改成米色、三層）：靠牆放在地上，
// 有頂板、底板、中間兩片層板（三格）、左右側板、背板，前面是開的。架子上放 10 個藍色小方塊，正面分別寫 0~9，亂序擺放
// （使用者要求亂序、位置也要亂；每格數量和位置是我自己決定的，見 cubes 陣列）
static constexpr double red_shelf_u1 = 0.37, red_shelf_u2 = 0.63, red_shelf_t = 0.22, red_shelf_top = 0.3;
// 方塊隨便擺（使用者 2026-12-18 說要真的亂，不要排整齊）：每格數量不同、左右間距不規則、前後深淺不一。
// {層（由下往上）, 左右位置（0 = 左側板、1 = 右側板）, 前後（0 = 背板、1 = 前緣）, 數字}；同一層要由後往前排（後面的先畫）
struct ShelfCube { int level; double x, depth; int digit; };
static const ShelfCube shelf_cubes[10] = {
	{0, 0.62, 0.30, 3}, {0, 0.14, 0.55, 8},
	{1, 0.80, 0.28, 1}, {1, 0.47, 0.42, 6}, {1, 0.10, 0.62, 0}, {1, 0.27, 0.70, 5},
	{2, 0.36, 0.30, 9}, {2, 0.88, 0.45, 2}, {2, 0.55, 0.62, 4}, {2, 0.13, 0.66, 7},
};
static constexpr double shelf_side = 0.012, shelf_base = 0.012;
// 方塊中心的 u 和放的高度 h
static void
shelf_cube_pos(const ShelfCube &c, double &uc, double &h) {
	const double inner1 = red_shelf_u1 + shelf_side + 0.014, inner2 = red_shelf_u2 - shelf_side - 0.014;
	uc = inner1 + (inner2 - inner1) * c.x;
	h = shelf_base + (red_shelf_top - shelf_base) / 3 * c.level;
}
// 方塊在畫面上的外框（點擊用，房間座標）
static Rectangle
shelf_cube_rect(const RoomProjection &R, int k) {
	double uc, h;
	shelf_cube_pos(shelf_cubes[k], uc, h);
	const double du = 0.012, ch = 0.027, T = red_shelf_t, tc = shelf_cubes[k].depth;
	float xa, ya, xb, yb;
	R.at(T * (tc + 0.2), uc - du, h, xa, yb);
	R.at(T * (tc - 0.2), uc + du, h + ch, xb, ya);
	float xc, yc;
	R.at(T * (tc + 0.2), uc + du, h, xc, yc);
	return Rectangle(std::min(xa, xb), std::min(ya, yb), std::max(xb, xc), std::max(yb, yc));
}
static std::string shelf_cube_id(int digit) { return "num_cube_" + std::to_string(digit); }
// 數字方塊的物品欄圖示：藍色小方塊（頂面、右側面、正面），正面寫數字
static void
draw_num_cube_icon(float cx, float cy, float s, int digit) {
	const ALLEGRO_COLOR fill = al_map_rgb(150, 200, 250), topc = al_map_rgb(190, 225, 255), sidec = al_map_rgb(110, 165, 230);
	const ALLEGRO_COLOR line = al_map_rgb(60, 120, 210);
	const float x1 = cx - s / 2, y1 = cy - s / 2 + s * 0.12f, x2 = cx + s / 2 - s * 0.15f, y2 = cy + s / 2, d = s * 0.15f;
	draw_quad({x1, y1, x2, y1, x2 + d, y1 - d, x1 + d, y1 - d}, topc, line, 1.5f);
	draw_quad({x2, y1, x2 + d, y1 - d, x2 + d, y2 - d, x2, y2}, sidec, line, 1.5f);
	al_draw_filled_rectangle(x1, y1, x2, y2, fill);
	al_draw_rectangle(x1, y1, x2, y2, line, 1.5f);
	const char text[2] = {static_cast<char>('0' + digit), 0};
	draw_scaled_text((x1 + x2) / 2, (y1 + y2) / 2, (y2 - y1) * 0.75f, al_map_rgb(30, 60, 120), text);
}
static void
draw_red_shelf(const RoomProjection &R) {
	// 米色木頭（跟角落層架的木板同色 #E6C896）
	const ALLEGRO_COLOR wood = al_map_rgb(215, 182, 128), wood_dark = al_map_rgb(190, 158, 108), wood_light = al_map_rgb(230, 200, 150);
	const ALLEGRO_COLOR edge = al_map_rgb(140, 110, 65);
	const double u1 = red_shelf_u1, u2 = red_shelf_u2, T = red_shelf_t, top = red_shelf_top;
	const double side = 0.012, thick = 0.012; // 側板的寬（u）、層板的厚（h）
	const double base = 0.012, step = (top - base) / 3;
	draw_quad(R.front_quad(0, u1, u2, 0, top), wood_dark, edge, 2); // 背板
	// 左右側板朝內的那一面
	auto side_face = [&](double u, ALLEGRO_COLOR c) {
		float a[8];
		R.at(0, u, top, a[0], a[1]); R.at(T, u, top, a[2], a[3]); R.at(T, u, 0, a[4], a[5]); R.at(0, u, 0, a[6], a[7]);
		draw_quad({a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7]}, c, edge, 2);
	};
	side_face(u1 + side, wood);
	side_face(u2 - side, wood);
	// 藍色小方塊：h 是放的高度，uc 是中心，正面寫數字 digit
	auto cube = [&](double uc, double h, double tc, int digit) { // tc：方塊中心在架子深度的哪裡（0 = 貼背板、1 = 最前面）
		const double du = 0.012, ch = 0.027, tb = T * (tc - 0.2), tf = T * (tc + 0.2);
		const ALLEGRO_COLOR fill = al_map_rgb(150, 200, 250), topc = al_map_rgb(190, 225, 255), sidec = al_map_rgb(110, 165, 230);
		const ALLEGRO_COLOR line = al_map_rgb(60, 120, 210);
		float a[8];
		const double us = uc < 0.5 ? uc + du : uc - du;
		R.at(tb, us, h + ch, a[0], a[1]); R.at(tf, us, h + ch, a[2], a[3]); R.at(tf, us, h, a[4], a[5]); R.at(tb, us, h, a[6], a[7]);
		draw_quad({a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7]}, sidec, line, 1.5f); // 朝房間中間那一面
		draw_quad(R.floor_quad(tb, tf, uc - du, uc + du, h + ch), topc, line, 1.5f);   // 頂面
		const std::vector<float> f = R.front_quad(tf, uc - du, uc + du, h, h + ch);
		draw_quad(f, fill, line, 1.5f);                                                 // 正面
		const char text[2] = {static_cast<char>('0' + digit), 0};
		draw_scaled_text((f[0] + f[2]) / 2, (f[1] + f[5]) / 2, (f[5] - f[1]) * 0.8f, al_map_rgb(30, 60, 120), text);
	};
	// 由下往上畫：每一片層板（頂面 + 前緣），再畫放在上面的方塊；上面的層板會蓋住下面格子的後半
	for(int i = 0; i < 3; ++i) {
		const double h = base + step * i;
		draw_quad(R.floor_quad(0, T, u1 + side, u2 - side, h), wood_light, edge, 1.5f);
		draw_quad(R.front_quad(T, u1 + side, u2 - side, h - thick, h), wood, edge, 1.5f);
		for(int k = 0; k < 10; ++k) {
			const ShelfCube &c = shelf_cubes[k];
			if(c.level != i || PS.shelf_cube_taken[k]) continue; // 撿走的不畫
			double uc, hh;
			shelf_cube_pos(c, uc, hh);
			cube(uc, hh, c.depth, c.digit);
		}
	}
	// 頂板
	draw_quad(R.floor_quad(0, T, u1, u2, top), wood_light, edge, 2);
	draw_quad(R.front_quad(T, u1, u2, top - thick, top), wood, edge, 2);
	// 左右側板的前緣（板子厚度）
	draw_quad(R.front_quad(T, u1, u1 + side, 0, top), wood, edge, 2);
	draw_quad(R.front_quad(T, u2 - side, u2, 0, top), wood, edge, 2);
}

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

static constexpr double keypad_a1 = 0.37, keypad_a2 = 0.53, keypad_b1 = 0.44, keypad_b2 = 0.98; // 數字鍵盤在桌面上的位置（desk_top_point 的座標）
// 綠色 USB 在桌面上的範圍（a1 ~ a2 左右、b1 ~ b2 前後，含銀色接頭）
// 往右上（右、往後）移一點，離滑鼠遠一點（使用者 2026-12-17 要求）：原本 a 0.60~0.76、b 0.22~0.38
static constexpr double gusb_da = 0.10, gusb_db = -0.06;
static constexpr double gusb_a1 = 0.60 + gusb_da, gusb_a2 = 0.76 + gusb_da, gusb_b1 = 0.22 + gusb_db, gusb_b2 = 0.38 + gusb_db;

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
	if(!PS.green_usb_taken) {
		draw_quad(top_quad(0.67 + gusb_da, gusb_a2, 0.235 + gusb_db, 0.365 + gusb_db), al_map_rgb(205, 205, 210), al_map_rgb(70, 70, 75), 1);
		front_strip(0.67 + gusb_da, gusb_a2, 0.365 + gusb_db, 3.5f, al_map_rgb(160, 160, 165), al_map_rgb(70, 70, 75));
		draw_quad(top_quad(0.685, 0.71, 0.27, 0.33), al_map_rgb(60, 60, 65), al_map_rgb(60, 60, 65), 0);
		draw_quad(top_quad(0.725 + gusb_da, 0.75 + gusb_da, 0.27 + gusb_db, 0.33 + gusb_db), al_map_rgb(60, 60, 65), al_map_rgb(60, 60, 65), 0);
		draw_quad(top_quad(gusb_a1, 0.67 + gusb_da, gusb_b1, gusb_b2), al_map_rgb(70, 200, 80), al_map_rgb(25, 105, 35), 1);
		front_strip(gusb_a1, 0.67 + gusb_da, gusb_b2, 4, al_map_rgb(45, 150, 55), al_map_rgb(25, 105, 35));
	}

	// 數字鍵盤（照使用者給的參考圖）：黑色機身，上方一條空白和綠色指示燈，下面 4 欄 x 5 列黑色按鍵，
	// 右下角的 Enter 佔兩列高（Num Lock / * -、7 8 9 +、4 5 6 Back Space、1 2 3 Enter、0 000 .）
	// 數字鍵盤一開始不在桌上（在隔間二東南角的層架上），撿起來插到電腦上之後才畫（使用者 2026-12-16 要求）
	if(PS.keypad_plugged) {
	const double ka1 = keypad_a1, ka2 = keypad_a2, kb1 = keypad_b1, kb2 = keypad_b2;
	// 鍵盤的線：從鍵盤後緣中間接到螢幕的底座後面
	{
		float x0, y0, x1, y1, x2, y2;
		on_top((ka1 + ka2) / 2, kb1, x0, y0);
		on_top((ka1 + ka2) / 2, 0.3, x1, y1);
		on_top(0.5, 0.2, x2, y2);
		al_draw_line(x0, y0, x1, y1, al_map_rgb(15, 15, 15), 2);
		al_draw_line(x1, y1, x2, y2, al_map_rgb(15, 15, 15), 2);
	}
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
	}
	// 滑鼠（參考圖沒有，使用者要求加的）：鍵盤右邊，黑色的橢圓，中間一條縫分出左右鍵
	float mcx, mcy;
	on_top(0.66, 0.66, mcx, mcy);
	al_draw_filled_ellipse(mcx, mcy + 2, 8, 6, line);
	al_draw_filled_ellipse(mcx, mcy, 7.5f, 5.5f, al_map_rgb(50, 50, 55));
	al_draw_line(mcx, mcy - 5.5f, mcx, mcy - 1, al_map_rgb(120, 120, 125), 1.2f);
	al_draw_filled_circle(mcx, mcy - 3, 1.2f, al_map_rgb(160, 160, 160));
}

// 電腦螢幕黑色那塊的範圍（跟 draw_computer_desk 裡的算法一樣）
static Rectangle
desk_screen_rect(const RoomProjection &R) {
	float sx, sy;
	desk_top_point(R, 0.5, 0.22, sx, sy);
	const float mw = desk_monitor_w, mh = desk_monitor_h;
	const float my2 = sy - 20, my1 = my2 - mh, mx1 = sx - mw / 2, mx2 = sx + mw / 2;
	return Rectangle(mx1 + 7, my1 + 7, mx2 - 7, my2 - 11);
}

// 紅色雷射高度線的高度（佔牆高）：層架從上數第二層木板 + 魔方高度的一半（同 ViewManager 的 rubik_box）
static constexpr double laser_height = 0.03 + (2.0 / 3.0 - 0.03) * 3 / 4 + 0.07 / 2;
// 第 7 面下層置物板的高度：牆上由上往下數第二條橫線（層架第 3 層木板，使用者 2026-12-17 要求）
static constexpr double study_shelf2_h = 0.03 + (2.0 / 3.0 - 0.03) * 3 / 4;

// 書桌的大小：前緣的左右、離牆的深度、高度用 RoomProjection 的單位；頂面看起來的深度用像素
static constexpr double study_u1 = 0.36, study_u2 = 0.64, study_t2 = 0.35, study_top = 0.3;
static constexpr double study_top_depth = 40, study_top_inset = 22;

// 第 7 面書桌的兩個抽屜（使用者 2026-12-18 要求可以拉開）：0 左、1 右；右邊抽屜裡放一把剪刀
static constexpr float study_drawer_pull = 34; // 拉開後抽屜正面往下（往玩家這邊）移多少像素

// 書桌抽屜在畫面上的範圍（關著時的抽屜正面），跟 draw_study_desk 的算法一樣
static Rectangle
study_drawer_rect(const RoomProjection &R, int k) {
	float fx1, fy, fx2, tmp;
	R.at(study_t2, study_u1, study_top, fx1, fy);
	R.at(study_t2, study_u2, study_top, fx2, tmp);
	const float thick = 8, apron = 30, leg = 10;
	const float ax1 = fx1 + 3 + leg, ax2 = fx2 - 3 - leg, ay1 = fy + thick, ay2 = ay1 + apron, mid = (ax1 + ax2) / 2;
	return k == 0 ? Rectangle(ax1, ay1, mid, ay2) : Rectangle(mid, ay1, ax2, ay2);
}

// 拉開的抽屜裡面（看得到的底板）的範圍：剪刀放在這裡、點這裡撿剪刀
static Rectangle
study_drawer_inside(const RoomProjection &R, int k) {
	const Rectangle d = study_drawer_rect(R, k);
	return Rectangle(d.x1 + 2, d.y1 + 4, d.x2 - 2, d.y1 + study_drawer_pull);
}

// 剪刀（使用者 2026-12-18 要求）：橫躺，左邊兩個紅色握把圈、右邊兩片交叉的銀色刀刃，r 是外框
static void
draw_scissors(const Rectangle &r) {
	const float w = r.x2 - r.x1, h = r.y2 - r.y1, cy = (r.y1 + r.y2) / 2;
	const float px = r.x1 + w * 0.45f;                                  // 軸心
	const float lw = std::max(1.5f, h * 0.12f);
	const ALLEGRO_COLOR blade = al_map_rgb(200, 205, 212), blade_edge = al_map_rgb(95, 100, 110);
	const ALLEGRO_COLOR grip = al_map_rgb(210, 45, 45), grip_dark = al_map_rgb(130, 20, 20);
	// 刀刃：從軸心往右上、右下張開一點的兩個細長三角形
	al_draw_filled_triangle(px - w * 0.06f, cy - h * 0.06f, px + w * 0.02f, cy + h * 0.1f, r.x2, cy - h * 0.22f, blade);
	al_draw_triangle(px - w * 0.06f, cy - h * 0.06f, px + w * 0.02f, cy + h * 0.1f, r.x2, cy - h * 0.22f, blade_edge, 1);
	al_draw_filled_triangle(px - w * 0.06f, cy + h * 0.06f, px + w * 0.02f, cy - h * 0.1f, r.x2 - w * 0.02f, cy + h * 0.22f, blade);
	al_draw_triangle(px - w * 0.06f, cy + h * 0.06f, px + w * 0.02f, cy - h * 0.1f, r.x2 - w * 0.02f, cy + h * 0.22f, blade_edge, 1);
	// 握把：兩個紅色的圈，用短柄接到軸心
	const float gr = h * 0.22f;
	const float gx = r.x1 + gr + lw, gy[2] = {cy - h * 0.26f, cy + h * 0.26f};
	for(int i = 0; i < 2; ++i) {
		al_draw_line(gx + gr * 0.7f, gy[i], px, cy, grip, lw * 1.6f);
		al_draw_filled_ellipse(gx, gy[i], gr * 1.25f, gr, grip);
		al_draw_filled_ellipse(gx, gy[i], gr * 0.6f, gr * 0.45f, al_map_rgb(245, 240, 232));
		al_draw_ellipse(gx, gy[i], gr * 1.25f, gr, grip_dark, 1);
	}
	al_draw_filled_circle(px, cy, std::max(1.5f, h * 0.07f), al_map_rgb(70, 70, 75)); // 軸心螺絲
}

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
	// 上面那片：在紅線上方。使用者 2026-12-17 要求只看得到邊緣（跟眼睛差不多高，看不到頂面）：
	// 只畫前緣一條長方形，左右寬度和下面那片的前緣一樣，高度是圖上量的（約前緣厚度的 1.6 倍）
	{
		const float back_y = wy - 92, d = 16, out = 10, h = 13;
		const float y1 = back_y + d - h / 2, y2 = back_y + d + h / 2;
		al_draw_filled_rectangle(wx1 - out, y1, wx2 + out, y2, al_map_rgb(215, 156, 111));
		al_draw_rectangle(wx1 - out, y1, wx2 + out, y2, board_edge, 2);
	}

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
	// 下層置物板：頂面後緣對齊牆上由上往下數第二條橫線（層架第 3 層木板的高度，使用者 2026-12-17 要求往下移）。
	// 畫在牆上鏡子後面，蓋住鏡子的上緣（鏡子大小不變）
	{
		float tx, ly;
		R.at(0, 0.5, study_shelf2_h, tx, ly);
		shelf_board(ly);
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
		if(!PS.study_drawer_open[k]) { al_draw_filled_circle(cx, cy, 3.5f, al_map_rgb(70, 50, 35)); continue; }
		// 拉開的抽屜（使用者 2026-12-18 要求）：原本的位置變成深色的洞，抽屜往玩家這邊拉出來，
		// 從上面看得到抽屜裡面的底板（右邊抽屜放著剪刀），正面跟著往下移、近一點所以左右寬一點
		const Rectangle dr = study_drawer_rect(R, k);
		// 先轉成 float：draw_quad 的座標是 float，直接用 Rectangle 的 double 會出現 narrowing conversion 警告
		const struct { float x1, y1, x2, y2; } d{float(dr.x1), float(dr.y1), float(dr.x2), float(dr.y2)};
		const float p = study_drawer_pull, o = 3;
		al_draw_filled_rectangle(d.x1 + 1, d.y1 + 1, d.x2 - 1, d.y2 - 1, al_map_rgb(45, 30, 18));
		draw_quad({d.x1 + 2, d.y1 + 4, d.x2 - 2, d.y1 + 4, d.x2 + o, d.y1 + p, d.x1 - o, d.y1 + p}, al_map_rgb(190, 140, 88), edge, 1.5f); // 底板
		draw_quad({d.x1 - o, d.y1 + p, d.x1 + 2, d.y1 + 4, d.x1 + 2, d.y1 + 9, d.x1 - o, d.y1 + p + 5}, wood_dark, edge, 1); // 左側板
		draw_quad({d.x2 + o, d.y1 + p, d.x2 - 2, d.y1 + 4, d.x2 - 2, d.y1 + 9, d.x2 + o, d.y1 + p + 5}, wood_dark, edge, 1); // 右側板
		if(k == 1 && !PS.scissors_taken) {
			const Rectangle in = study_drawer_inside(R, k);
			const float sw = (in.x2 - in.x1) * 0.62f, sh = sw * 0.42f, scx = (in.x1 + in.x2) / 2, scy = (in.y1 + in.y2) / 2 + 2;
			draw_scissors(Rectangle(scx - sw / 2, scy - sh / 2, scx + sw / 2, scy + sh / 2));
		}
		al_draw_filled_rectangle(d.x1 - o, d.y1 + p, d.x2 + o, d.y2 + p + o, wood);  // 抽屜正面
		al_draw_rectangle(d.x1 - o, d.y1 + p, d.x2 + o, d.y2 + p + o, edge, 2);
		al_draw_filled_circle(cx, (d.y1 + d.y2) / 2 + p + o / 2, 3.5f, al_map_rgb(70, 50, 35));
	}
}

// 七段數字：segs 的第 0~6 位依序是 上、右上、右下、下、左下、左上、中間，1 表示亮
// 第 i 段在 r 裡的線段（兩端點）和粗細（畫圖和判斷點到哪一段共用）
static void
seven_segment_line(const Rectangle &r, int i, float &x1, float &y1, float &x2, float &y2, float &t) {
	const float w = r.x2 - r.x1, h = r.y2 - r.y1;
	t = std::max(1.0f, std::min(w, h) * 0.16f);
	const float g = t * 0.6f;
	const float xl = r.x1 + t / 2, xr = r.x2 - t / 2, yt = r.y1 + t / 2, ym = (r.y1 + r.y2) / 2, yb = r.y2 - t / 2;
	const float seg[7][4] = {
		{xl + g, yt, xr - g, yt}, {xr, yt + g, xr, ym - g}, {xr, ym + g, xr, yb - g}, {xl + g, yb, xr - g, yb},
		{xl, ym + g, xl, yb - g}, {xl, yt + g, xl, ym - g}, {xl + g, ym, xr - g, ym}};
	x1 = seg[i][0]; y1 = seg[i][1]; x2 = seg[i][2]; y2 = seg[i][3];
}

// 畫一個七段數字：亮的段用顏色 c，暗的段用很暗的同色（看得出那裡有一段可以點）
static void
draw_seven_segment(const Rectangle &r, int segs, ALLEGRO_COLOR c) {
	unsigned char cr, cg, cb;
	al_unmap_rgb(c, &cr, &cg, &cb);
	const ALLEGRO_COLOR dim = al_map_rgb(25 + cr / 7, 25 + cg / 7, 25 + cb / 7);
	for(int i = 0; i < 7; ++i) {
		float x1, y1, x2, y2, t;
		seven_segment_line(r, i, x1, y1, x2, y2, t);
		al_draw_line(x1, y1, x2, y2, (segs >> i & 1) ? c : dim, t);
	}
}

// 第 5 面箱子的電子數字（使用者 2026-12-16）：三個七段數字，每一段點了亮暗切換（在箱子特寫裡點），
// 排出 783 箱子就打開（2026-12-20 從 873 改）。一開始全暗
// 灰色 USB 放在第 5 面 873 密碼箱裡（使用者 2026-12-18 要求）：箱子打開後躺在門框裡的左下角，在特寫裡點來撿
static PickupItem *box_usb_item = nullptr;
static Rectangle
box_usb_rect(const Rectangle &a, float k) {
	const float px1 = a.x1 + 8 * k, py2 = a.y2 - 8 * k, s = 18 * k;
	return Rectangle(px1 + 2 * k, py2 - s, px1 + 2 * k + s, py2);
}

// 箱子正面 a（放大 k 倍）裡內門的把手範圍：內門右邊中間一根直的把手
static Rectangle
box_handle_rect(const Rectangle &a, float k) {
	const float px2 = a.x2 - 8 * k, cy = (a.y1 + a.y2) / 2;
	return Rectangle(px2 - 9 * k, cy - 10 * k, px2 - 5 * k, cy + 10 * k);
}

// 第 i 個數字的顏色，由左到右：淡紫（紅 + 藍）、白（紅 + 綠 + 藍）、青（藍 + 綠）
static ALLEGRO_COLOR
box_digit_color(int i) {
	if(i == 0) return al_map_rgb(215, 160, 255);
	if(i == 1) return al_map_rgb(255, 255, 255);
	return al_map_rgb(60, 235, 245);
}

// 箱子正面 a（放大 k 倍時各種內縮也跟著放大）的第 i 個數字的範圍
static Rectangle
box_digit_rect(const Rectangle &a, float k, int i) {
	const float px1 = a.x1 + 8 * k, py1 = a.y1 + 8 * k, px2 = a.x2 - 8 * k, py2 = a.y2 - 8 * k;
	const float sx1 = px1 + 4 * k, sy1 = py1 + (py2 - py1) * 0.18f, sx2 = px2 - 4 * k, sy2 = py2 - (py2 - py1) * 0.18f;
	const float cw = (sx2 - sx1) / 3;
	return Rectangle(sx1 + cw * i + cw * 0.2f, sy1 + (sy2 - sy1) * 0.15f, sx1 + cw * (i + 1) - cw * 0.2f, sy2 - (sy2 - sy1) * 0.15f);
}

/**
 * @brief 箱子（照使用者 2026-12-16 的草圖）：正面 = a，很薄（只露出一點頂面），
 * 材質像保險箱：深灰色的鋼板、內縮一圈的面板、四個角的鉚釘。
 * k 是放大倍數（房間裡 1，特寫裡放大）；display 表示正面有沒有電子數字（只有第 5 面的箱子有）
 */
static void
draw_box_scaled(const Rectangle &a, float k, bool display) {
	const float x1 = a.x1, y1 = a.y1, x2 = a.x2, y2 = a.y2;
	const float d = 5 * k, in = 3 * k;  // 頂面看起來的高度、後緣左右各窄多少（使用者要求扁平一點：很薄的箱子）
	const ALLEGRO_COLOR edge = al_map_rgb(40, 42, 46);
	draw_quad({x1 + in, y1 - d, x2 - in, y1 - d, x2, y1, x1, y1}, al_map_rgb(140, 145, 152), edge, 1.5f * k);
	al_draw_filled_rectangle(x1, y1, x2, y2, al_map_rgb(92, 97, 105));
	al_draw_rectangle(x1, y1, x2, y2, edge, 2 * k);
	const float px1 = x1 + 8 * k, py1 = y1 + 8 * k, px2 = x2 - 8 * k, py2 = y2 - 8 * k;
	if(display && PS.box_open) {
		// 打開了（使用者 2026-12-16 要求）：正面的門以上緣為軸往上翻到後面（看起來很扁），不會擋到箱子高度的雷射光。
		// 門框裡面是一扇有把手的內門；內門打開後裡面是空的，看得到後面的鏡子（不畫，讓房間的鏡子露出來）
		const float fh = (y2 - y1) * 0.45f;
		draw_quad({x1 + in, y1 - d, x2 - in, y1 - d, x2 - in - 3 * k, y1 - d - fh, x1 + in + 3 * k, y1 - d - fh},
			al_map_rgb(78, 82, 90), edge, 1.5f * k); // 翻上去的門（看到的是門的內側）
		if(!PS.box_inner_open) {
			// 內門：深一點的鋼板，右邊中間一根把手
			al_draw_filled_rectangle(px1, py1, px2, py2, al_map_rgb(70, 74, 80));
			al_draw_rectangle(px1, py1, px2, py2, edge, 1.5f * k);
			const Rectangle hr = box_handle_rect(a, k);
			al_draw_filled_rounded_rectangle(hr.x1, hr.y1, hr.x2, hr.y2, 1.5f * k, 1.5f * k, al_map_rgb(200, 200, 205));
			al_draw_rounded_rectangle(hr.x1, hr.y1, hr.x2, hr.y2, 1.5f * k, 1.5f * k, al_map_rgb(90, 90, 95), 1 * k);
		} else {
			// 內門往左打開，只看到左邊一條很窄的門片。後面原本的小鏡子改成透明玻璃（使用者 2026-12-17），
			// 透過玻璃看到牆另一邊第 3 面箱子的背面（鋼板 + 四角鉚釘），再蓋一層淡青色的玻璃反光
			al_draw_filled_rectangle(px1, py1, px2, py2, al_map_rgb(84, 88, 96));
			{
				const float bx1 = px1 + 5 * k, by1 = py1 + 5 * k, bx2 = px2 - 5 * k, by2 = py2 - 5 * k;
				al_draw_filled_rectangle(bx1, by1, bx2, by2, al_map_rgb(96, 101, 109));
				al_draw_rectangle(bx1, by1, bx2, by2, al_map_rgb(55, 58, 64), 1 * k);
				const float rx[2] = {bx1 + 4 * k, bx2 - 4 * k}, ry[2] = {by1 + 4 * k, by2 - 4 * k};
				for(float x : rx)
					for(float y : ry) al_draw_filled_circle(x, y, 1.5f * k, al_map_rgb(150, 155, 162));
				// 第 3 面雷射箱背面中間的黑色孔（使用者 2026-12-17 草圖）
				const float hx = (bx1 + bx2) / 2, hy = (by1 + by2) / 2, hr = (bx2 - bx1) * 0.13f;
				al_draw_filled_circle(hx, hy, hr + 2 * k, al_map_rgb(150, 155, 162));
				al_draw_filled_circle(hx, hy, hr, al_map_rgb(12, 12, 14));
			}
			al_draw_filled_rectangle(px1, py1, px2, py2, al_map_rgba(40, 70, 75, 60)); // 玻璃的淡青色（premultiplied alpha）
			{
				// 兩條斜的反光
				const float w = px2 - px1, h = py2 - py1;
				const ALLEGRO_COLOR shine = al_map_rgba(110, 120, 120, 120);
				al_draw_line(px1 + w * 0.15f, py1 + h * 0.55f, px1 + w * 0.55f, py1 + h * 0.1f, shine, 3 * k);
				al_draw_line(px1 + w * 0.3f, py1 + h * 0.7f, px1 + w * 0.7f, py1 + h * 0.25f, shine, 1.5f * k);
			}
			draw_quad({px1, py1, px1 + 6 * k, py1 + 3 * k, px1 + 6 * k, py2 - 3 * k, px1, py2}, al_map_rgb(70, 74, 80), edge, 1 * k);
		}
		if(!PS.box_usb_taken) draw_usb_icon(box_usb_rect(a, k), al_map_rgb(200, 200, 205), al_map_rgb(110, 110, 118)); // 箱子裡的灰色 USB
		// 門框（外殼）蓋在最上面，看起來內門是在框裡面
		al_draw_filled_rectangle(x1, y1, x2, py1, al_map_rgb(92, 97, 105));
		al_draw_filled_rectangle(x1, py2, x2, y2, al_map_rgb(92, 97, 105));
		al_draw_filled_rectangle(x1, py1, px1, py2, al_map_rgb(92, 97, 105));
		al_draw_filled_rectangle(px2, py1, x2, py2, al_map_rgb(92, 97, 105));
		al_draw_rectangle(x1, y1, x2, y2, edge, 2 * k);
		al_draw_rectangle(px1, py1, px2, py2, edge, 1.5f * k);
		return;
	}
	// 內縮一圈的面板：上、左邊亮一點，下、右邊暗一點，看起來是壓出來的鋼板
	al_draw_filled_rectangle(px1, py1, px2, py2, al_map_rgb(105, 110, 118));
	al_draw_line(px1, py1, px2, py1, al_map_rgb(62, 66, 72), 2 * k);
	al_draw_line(px1, py1, px1, py2, al_map_rgb(62, 66, 72), 2 * k);
	al_draw_line(px1, py2, px2, py2, al_map_rgb(150, 155, 162), 2 * k);
	al_draw_line(px2, py1, px2, py2, al_map_rgb(150, 155, 162), 2 * k);
	if(display) {
		// 電子數字顯示（使用者 2026-12-16 草圖）：面板中間一塊黑色螢幕，三個七段數字
		const float sx1 = px1 + 4 * k, sy1 = py1 + (py2 - py1) * 0.18f, sx2 = px2 - 4 * k, sy2 = py2 - (py2 - py1) * 0.18f;
		al_draw_filled_rectangle(sx1, sy1, sx2, sy2, al_map_rgb(15, 15, 18));
		al_draw_rectangle(sx1, sy1, sx2, sy2, edge, 1.5f * k);
		for(int i = 0; i < 3; ++i) draw_seven_segment(box_digit_rect(a, k, i), PS.box_segs[i], box_digit_color(i));
	}
	// 四個角的鉚釘
	const float rx[2] = {x1 + 4 * k, x2 - 4 * k}, ry[2] = {y1 + 4 * k, y2 - 4 * k};
	for(float x : rx)
		for(float y : ry) {
			al_draw_filled_circle(x, y, 1.8f * k, al_map_rgb(170, 175, 182));
			al_draw_circle(x, y, 1.8f * k, edge, 0.8f * k);
		}
}

/**
 * @brief 第 3 面的雷射箱（使用者 2026-12-17 草圖，像 proposal 的機關 3）：從正前方稍微往下看的金屬方塊，
 * 跟房間的透視一樣：正面 = a（跟小鏡子位置一樣），後面那圈往左右各寬一點、往上高一點，看得到頂面和左右兩個側面。
 * 頂面由左到右三顆燈：藍、紅、綠（還沒亮）。正面和左側面各一個黑色的孔（右側面沒有），
 * 孔的高度都對齊紅色雷射高度線（= 正面的中心高度），左右都在那一面的中間（使用者 2026-12-17 要求）
 */

// 卡片（使用者 2026-12-17 草圖 IMG_0208，取代原本的感應磁扣）：橫的白卡，正面紅 N、藍 o、綠 . 再一團黑色，
// 背面上緣一條黑色磁條、中間灰色的 15。r 是卡片外框，back = true 畫背面。定義在 draw_scaled_text 後面
static void draw_key_card(const Rectangle &r, bool back);
static void draw_black_cube(float cx, float cy, float s); // 定義在魔方陣 B 格那段
static void draw_exit_star(float cx, float cy, float r); // 定義在出口門那段
static void draw_mirror_painted_strokes(float gx1, float gy1, float gx2, float gy2); // 定義在出口門那段

static void
draw_laser_box(const Rectangle &a) {
	const float x1 = a.x1, y1 = a.y1, x2 = a.x2, y2 = a.y2, w = x2 - x1;
	const float e = w * 0.08f, up = w * 0.12f, up_b = w * 0.04f; // 後面那圈：左右各寬 e、上緣高 up、下緣高 up_b（使用者要求比例跟原本的薄箱子一樣，側面幾乎看不到沒關係）
	const float bx1 = x1 - e, bx2 = x2 + e, by1 = y1 - up, by2 = y2 - up_b;
	const ALLEGRO_COLOR edge = al_map_rgb(40, 42, 46);
	// 左右側面（暗一點）、頂面（亮一點）、正面
	draw_quad({bx1, by1, x1, y1, x1, y2, bx1, by2}, al_map_rgb(78, 82, 90), edge, 2);
	draw_quad({x2, y1, bx2, by1, bx2, by2, x2, y2}, al_map_rgb(78, 82, 90), edge, 2);
	draw_quad({bx1, by1, bx2, by1, x2, y1, x1, y1}, al_map_rgb(150, 155, 162), edge, 2);
	al_draw_filled_rectangle(x1, y1, x2, y2, al_map_rgb(105, 110, 118));
	al_draw_rectangle(x1, y1, x2, y2, edge, 2);
	// 正面的鉚釘
	const float rx[2] = {x1 + 5, x2 - 5}, ry[2] = {y1 + 5, y2 - 5};
	for(float x : rx)
		for(float y : ry) al_draw_filled_circle(x, y, 1.8f, al_map_rgb(170, 175, 182));
	// 孔：金屬圈 + 黑洞，高度都在紅線（正面中心的高度）
	const float cx = (x1 + x2) / 2, cy = (y1 + y2) / 2, r = w * 0.11f;
	al_draw_filled_circle(cx, cy, r + 3, al_map_rgb(175, 180, 188));
	al_draw_circle(cx, cy, r + 3, edge, 1);
	al_draw_filled_circle(cx, cy, r, al_map_rgb(12, 12, 14));
	// 左側面的孔（右側面沒有孔，使用者 2026-12-17）：在側面左右的中間，側面看起來是扁的橢圓
	{
		const float sx = (bx1 + x1) / 2, sr = std::max(1.0f, e * 0.3f);
		al_draw_filled_ellipse(sx, cy, sr + 1, r + 2, al_map_rgb(150, 155, 162));
		al_draw_filled_ellipse(sx, cy, sr, r, al_map_rgb(12, 12, 14));
	}
	// 頂面的三顆燈：藍、紅、綠，排在頂面前後的中間
	const ALLEGRO_COLOR lamp[3] = {al_map_rgb(70, 120, 210), al_map_rgb(210, 70, 70), al_map_rgb(60, 160, 80)};
	const float ly = (y1 + by1) / 2 + 1;
	for(int i = 0; i < 3; ++i) {
		const float lx = cx + (i - 1) * w * 0.3f;
		const float lr = w * 0.085f, lh = w * 0.24f;
		// 亮的燈：燈罩變亮、外面一圈半透明的光暈
		const ALLEGRO_COLOR lit[3] = {al_map_rgb(150, 210, 255), al_map_rgb(255, 150, 140), al_map_rgb(150, 240, 160)};
		const ALLEGRO_COLOR glow[3] = {al_map_rgba(40, 110, 200, 90), al_map_rgba(200, 50, 40, 90), al_map_rgba(40, 170, 60, 90)};
		const ALLEGRO_COLOR body = PS.laser_box_lit[i] ? lit[i] : lamp[i];
		if(PS.laser_box_lit[i]) al_draw_filled_circle(lx, ly - lh * 0.55f, lh * 0.95f, glow[i]);
		al_draw_filled_rectangle(lx - lr - 2, ly - 2, lx + lr + 2, ly + 2, al_map_rgb(60, 62, 68)); // 底座
		al_draw_filled_rectangle(lx - lr, ly - 2 - (lh - lr), lx + lr, ly - 2, body);                 // 燈罩
		al_draw_filled_pieslice(lx, ly - 2 - (lh - lr), lr, ALLEGRO_PI, ALLEGRO_PI, body);           // 圓頂
		al_draw_line(lx - lr * 0.4f, ly - lh + 1, lx - lr * 0.4f, ly - 4, al_map_rgba(220, 220, 220, 200), 1.5f); // 反光
		al_draw_rectangle(lx - lr - 2, ly - 2, lx + lr + 2, ly + 2, edge, 1);
	}
	if(!PS.laser_box_open) return;
	// 打開了：正面那片門以下緣為軸往前翻下來，裡面是深色的空間，放著一張卡片
	const float h = y2 - y1, in = 4;
	al_draw_filled_rectangle(x1 + in, y1 + in, x2 - in, y2, al_map_rgb(28, 30, 34));
	draw_quad({x1 + in, y1 + in, x2 - in, y1 + in, x2 - in - 6, y1 + in + 6, x1 + in + 6, y1 + in + 6}, al_map_rgb(45, 48, 54), edge, 0); // 裡面的頂
	draw_quad({x1 + in + 6, y2 - 8, x2 - in - 6, y2 - 8, x2 - in, y2, x1 + in, y2}, al_map_rgb(60, 63, 70), edge, 0);             // 裡面的底
	if(!PS.key_card_taken) {
		// 卡片正面朝外、平放在箱子底的左邊（不被從正面射進來的藍光擋住）
		const float cw = w * 0.36f, ch = cw / 1.6f, cxl = x1 + in + 3;
		draw_key_card(Rectangle(cxl, y2 - 3 - ch, cxl + cw, y2 - 3), false);
	}
	const float dh = h * 0.3f; // 翻下來的門（靠近玩家，所以往左右各寬一點）
	draw_quad({x1, y2, x2, y2, x2 + 3, y2 + dh, x1 - 3, y2 + dh}, al_map_rgb(118, 123, 131), edge, 2);
}

// 三顆燈都亮了而且還沒開：雷射箱打開（proposal 關卡五）。在每個會讓燈亮的地方、顯示完自己的訊息之後呼叫
static void
check_laser_box(ViewManager &VM) {
	if(PS.laser_box_open || !PS.laser_box_lit[0] || !PS.laser_box_lit[1] || !PS.laser_box_lit[2]) return;
	PS.laser_box_open = true;
	// 雷射相關不顯示文字（使用者 2026-12-18 要求）
}
static void draw_box_digits(const Rectangle &a) { draw_box_scaled(a, 1, true); } // 第 5 面的箱子（有電子數字）

/**
 * @brief 上鎖的櫃子（照使用者 2026-12-16 的草圖，後來要求寬一點、自然一點）：正面 = a，
 * 上面看得到頂面（箱子就放在上面），兩扇門，右邊那扇靠中間有一個鎖孔，底下一條踢腳板。
 */

// 綠色雷射開著時，第 7 面貼了三角鏡就用 green_2（被鏡子反射），沒貼用 green_1；
// green_2 而且第 5 面箱子的內門（藏著鏡子）打開了，第 3 面雷射箱的綠燈亮（使用者 2026-12-17 要求）
static void
update_green_pattern(ViewManager &VM) {
	if(!VM.laser_on("green_1") && !VM.laser_on("green_2")) return;
	const bool g2 = !PS.pad7_mirror.empty();
	VM.set_laser("green_1", !g2);
	VM.set_laser("green_2", g2);
	PS.laser_box_lit[2] = g2 && PS.box_inner_open;
}
static constexpr float pad7_mirror_h = 67; // 第 7 面三角鏡的高（照使用者 2026-12-17 的示意圖，和置物板的比例量出來）

// 三角鏡的材質（使用者 2026-12-17 要求從透明玻璃改成金屬，像一般的鏡子）：鏡面是淡藍色（照使用者 2026-12-17 的示意圖），
// 側面暗一點，頂面是淡淡的金屬灰，外框和房間鏡子的外框一樣
static ALLEGRO_COLOR tri_mirror_face() { return al_map_rgb(200, 236, 250); } // 淡藍色鏡面（使用者 2026-12-17 的示意圖）
static ALLEGRO_COLOR tri_mirror_side() { return al_map_rgb(176, 214, 232); }
static ALLEGRO_COLOR tri_mirror_top() { return al_map_rgb(214, 222, 226); }
static ALLEGRO_COLOR tri_mirror_edge() { return al_map_rgb(70, 90, 105); }

/**
 * @brief 第 7 面牆上的小黑色正方形，貼了三角鏡就把三角鏡畫上去（使用者 2026-12-17 要求）。
 * @details 三角鏡的黑色那面（正方形）貼齊牆上的黑色正方形、站在下層置物板上；頂面直角三角形的直角在右後方，
 * 斜邊那面（金屬鏡面）朝左前方。
 */
static void
draw_pad7(const Rectangle &sq, float shelf_y) {
	// 藍色三角形貼紙（使用者 2026-12-17 要求，原本是黑色正方形）：2026-12-18 改成平貼在第二層置物板的台面上。
	// 寬度和原本一樣，尖端朝牆、底邊靠前緣；平放在台面上看起來是壓扁的（高度只有台面深度 16 像素裡的 10 像素）。
	// 白色細邊、左邊一道淡淡的反光。三角鏡一樣放在這裡
	{
		const float bx1 = sq.x1, bx2 = sq.x2, by = shelf_y + 13, ty = shelf_y + 3, cx = (sq.x1 + sq.x2) / 2;
		al_draw_filled_triangle(bx1, by, bx2, by, cx, ty, al_map_rgb(45, 110, 215));
		al_draw_triangle(bx1, by, bx2, by, cx, ty, al_map_rgb(235, 242, 255), 1.5f);
		al_draw_line(cx - (cx - bx1) * 0.3f, ty + (by - ty) * 0.35f, cx - (cx - bx1) * 0.6f, ty + (by - ty) * 0.75f,
			al_map_rgba(255, 255, 255, 140), 2);
	}
	if(PS.pad7_mirror.empty()) return;
	// 完全照使用者 2026-12-17 的示意圖（逐像素量的，圖上寬 36、高 42）：左右兩條直邊；上緣從左（高 7）斜升到右（高 0），
	// 下面一條水平線（高 8）和上緣圍出頂面的細三角形；下緣從左（高 35）斜降到右（高 42）。左下角在置物板後緣（sq.y2）
	const float H = pad7_mirror_h, W = H * 36 / 42, cx = (sq.x1 + sq.x2) / 2, by = shelf_y + H * 7 / 42, ty = by - H; // 左下角站在下層置物板的後緣（shelf_y）
	const float lx = cx - W / 2, rx = cx + W / 2;
	auto y = [ty, H](float n) { return ty + H * n / 42; };
	const ALLEGRO_COLOR edge = al_map_rgb(4, 36, 51), face = al_map_rgb(202, 238, 251);
	// 使用者 2026-12-17 晚上的新示意圖（逐像素量的，圖上寬 36、高 42）：一片四邊形，沒有頂面那條線。
	// 上緣水平（使用者 2026-12-17 要求，跟上面的檯子平行；整體大小不變，高 0），下緣從左（高 35）斜降到右（高 42）
	draw_quad({lx, y(0), rx, y(0), rx, y(42), lx, y(35)}, face, edge, 1.5f);
	// 頂面的前緣（使用者 2026-12-17 要求，看起來立體一點）：從左上角往右稍微斜下，幾乎貼著上緣
	al_draw_line(lx, y(0), rx, y(4), al_map_rgb(21, 96, 130), 1.2f);
	// 反光：和第 1 面門背面那顆一樣（距左邊 22% 的一條白線，粗 2.5，上下各留 4），跟著上下緣斜
	const float gx = lx + W * 0.22f;
	al_draw_line(gx, y(0) + 4, gx, y(35 + 7 * 0.22f) - 4, al_map_rgba(255, 255, 255, 220), 2.5f);
}

static void
draw_locked_cabinet(const Rectangle &a) {
	// 照使用者 2026-12-18 草圖、要求：跟角落層架同樣式（米色木板 #E6C896 + 黑色鐵柱），三層等高；
	// 最上層多一個上鎖的木櫃（兩扇門、右門銀色鎖孔），下面兩層是開放的層板（看得到後面的牆）
	const float x1 = a.x1, y1 = a.y1, x2 = a.x2, y2 = a.y2;
	const float d = 12, in = 8;     // 頂面看起來的高度、後緣左右各窄多少
	const ALLEGRO_COLOR board = al_map_rgb(0xE6, 0xC8, 0x96), metal = al_map_rgb(25, 25, 25);
	const ALLEGRO_COLOR door = al_map_rgb(0xC8, 0xA2, 0x7A) /* 跟三原色海報底一樣的淡咖啡色（使用者 2026-12-18 要求） */, inside = al_map_rgb(95, 72, 45), edge = al_map_rgb(120, 95, 55);
	const float top_y2 = y1 + (y2 - y1) / 3; // 上鎖櫃子的底：三層等高，各佔 1/3
	// 後面兩根柱子
	al_draw_line(x1 + in, y1 - d, x1 + in, y2 - d, metal, 5);
	al_draw_line(x2 - in, y1 - d, x2 - in, y2 - d, metal, 5);
	// 下面兩片層板：米色平面 + 黑色前橫桿
	for(float t : {0.5f, 0.96f}) {
		const float fy = top_y2 + (y2 - top_y2) * t, by = fy - d;
		draw_quad({x1 + in, by, x2 - in, by, x2, fy, x1, fy}, board, metal, 0);
		al_draw_line(x1, fy, x2, fy, metal, 6);
	}
	// 最上層的櫃子：頂面木板 + 正面米色門
	draw_quad({x1 + in, y1 - d, x2 - in, y1 - d, x2, y1, x1, y1}, board, metal, 0);
	al_draw_line(x1, y1, x2, y1, metal, 6);
	const float ix1 = x1 + 3, ix2 = x2 - 3, dy1 = y1 + 3, dy2 = top_y2 - 3, mid = (x1 + x2) / 2;
	al_draw_filled_rectangle(ix1, dy1, ix2, dy2, door);
	al_draw_line(x1, top_y2, x2, top_y2, metal, 6); // 櫃子底的橫桿
	// 前面兩根柱子（蓋在最前面）
	auto front_posts = [&]() {
		al_draw_line(x1, y1 - 2, x1, y2, metal, 7);
		al_draw_line(x2, y1 - 2, x2, y2, metal, 7);
	};
	const float W = x2 - x1, Hc = top_y2 - y1;
	if(PS.cabinet5_right_open || PS.cabinet5_left_open) {
		// 打開的那邊看得到裡面：深色內部、上面的內頂板、左右內壁，中間一片直的隔板（照使用者 2026-12-18 草圖）
		const float dep = 10;
		al_draw_filled_rectangle(ix1, dy1, ix2, dy2, inside);
		draw_quad({ix1, dy1, ix2, dy1, ix2 - dep, dy1 + 7, ix1 + dep, dy1 + 7}, board, edge, 1);
		const float fd = 13; // 底板看起來的深度（使用者 2026-12-18 要求底板看得到、比背板深）
		draw_quad({ix1, dy1, ix1 + dep, dy1 + 7, ix1 + dep, dy2 - fd, ix1, dy2}, board, edge, 1);
		draw_quad({ix2, dy1, ix2 - dep, dy1 + 7, ix2 - dep, dy2 - fd, ix2, dy2}, board, edge, 1);
		// 放東西的底板：比裡面的背板深一點
		draw_quad({ix1, dy2, ix2, dy2, ix2 - dep, dy2 - fd, ix1 + dep, dy2 - fd}, al_map_rgb(58, 42, 25), edge, 1);
		al_draw_filled_rectangle(mid - 2, dy1 + 7, mid + 2, dy2, board);
		al_draw_rectangle(mid - 2, dy1 + 7, mid + 2, dy2, edge, 1);
	}
	// 還關著的門
	if(!PS.cabinet5_left_open) {
		al_draw_filled_rectangle(ix1, dy1, mid - 1.5f, dy2, door);
		al_draw_rectangle(ix1 + 2, dy1 + 2, mid - 1.5f, dy2 - 2, edge, 1.5f);
	}
	if(!PS.cabinet5_right_open) {
		al_draw_filled_rectangle(mid + 1.5f, dy1, ix2, dy2, door);
		al_draw_rectangle(mid + 1.5f, dy1 + 2, ix2 - 2, dy2 - 2, edge, 1.5f);
		// 鎖孔：右邊那扇門靠中間、上下置中，銀色圓片上一個鑰匙孔（圓 + 下面的三角形）
		const float hx = mid + 14, hy = (dy1 + dy2) / 2;
		al_draw_filled_circle(hx, hy, 7, al_map_rgb(200, 202, 208));
		al_draw_circle(hx, hy, 7, al_map_rgb(100, 102, 108), 1.5f);
		al_draw_filled_circle(hx, hy - 1.5f, 2.2f, al_map_rgb(25, 25, 28));
		al_draw_filled_triangle(hx, hy - 1, hx - 2, hy + 4.5f, hx + 2, hy + 4.5f, al_map_rgb(25, 25, 28));
	}
	front_posts();
	// 打開的門：鉸鏈在櫃子外側，門板往前、往外轉開（使用者 2026-12-18 要求）：寬度是原本（W * 0.38）的一半，
	// 上下緣都接近水平（外緣只往下一點點），門板有一點漸層，越靠近櫃子（鉸鏈那邊）越深
	const float ow = W * 0.19f, top_drop = Hc * 0.03f, bot_drop = Hc * 0.07f;
	const ALLEGRO_COLOR door_dark = al_map_rgb(0xC8 * 0.8f, 0xA2 * 0.8f, 0x7A * 0.8f);
	auto open_door = [&](float hx, float sgn) { // hx：鉸鏈的 x，sgn：往左 -1、往右 +1
		const float ox = hx + sgn * ow;
		ALLEGRO_VERTEX v[4] = {
			{hx, y1 + 2, 0, 0, 0, door_dark},
			{ox, y1 + 2 + top_drop, 0, 0, 0, door},
			{ox, top_y2 + bot_drop, 0, 0, 0, door},
			{hx, top_y2, 0, 0, 0, door_dark},
		};
		al_draw_prim(v, nullptr, nullptr, 0, 4, ALLEGRO_PRIM_TRIANGLE_FAN);
		draw_quad({hx, y1 + 2, ox, y1 + 2 + top_drop, ox, top_y2 + bot_drop, hx, top_y2}, al_map_rgba(0, 0, 0, 0), edge, 1.5f);
	};
	if(PS.cabinet5_left_open) open_door(x1 - 3, -1);
	if(PS.cabinet5_right_open) open_door(x2 + 3, +1);
}

// 第 3 面抽屜櫃：三個抽屜（0 紅、1 藍、2 綠）打開了沒；拿對應顏色的 USB 點抽屜就會打開（使用者 2026-12-16 要求）
static const char *const drawer_usb[3] = {"usb_red", "usb_blue", "usb_green"}; // 每個抽屜要用的 USB（藍色 USB 藏在泰迪熊肚子裡，用剪刀剪開才拿得到）
static void draw_drawer_battery(const Rectangle &r); // 定義在 BatteryItem 後面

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

static void draw_lock_box(const Rectangle &cabinet); // 紅色抽屜裡的密碼箱（定義在下面）
static Rectangle desk_screen_rect(const RoomProjection &R); // 電腦螢幕黑色那塊的範圍（定義在下面）
