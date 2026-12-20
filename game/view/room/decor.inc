// 第 4 面的冷氣、泰迪熊，和牆上的各種裝飾（鏡子、畫框、空畫框）的畫法。
// 這個檔案只給 view/RoomSetup.cpp include（拆檔：2026-12-19，使用者要求整理程式碼），不要單獨編譯或在別的地方 include：
// 裡面用到的東西（PS、make_hotspot、RoomProjection……）都定義在 RoomSetup.cpp 或排在它前面的 .inc 裡，順序不能換。

/**
 * @brief 壁掛式分離式冷氣機（照使用者給的參考照片，沒有背景圖時的佔位畫法），塞在 a 這個範圍裡。
 * @details 冷氣掛得比眼睛高，所以除了白色的正面，還看得到底下那一面；出風口關著時導風板整片蓋住，打開時看得到裡面黑色的開口（PS.ac_vent_open）。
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
	if(PS.ac_vent_open) {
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
	// 右下角的小顯示窗：冷氣開著時亮綠燈，出風口下面畫幾條淡藍色的冷風
	al_draw_filled_rectangle(x2 - 22, yb + 3, x2 - 13, vy2 - 1, PS.ac_vent_open ? al_map_rgb(70, 220, 110) : al_map_rgb(200, 200, 198));
	if(PS.ac_vent_open)
		for(int k = 0; k < 5; ++k) {
			const float x = x1 + 40 + (x2 - x1 - 80) * k / 4.0f;
			for(int j = 0; j < 2; ++j) { // 只畫兩排，不要碰到牆上的編號「4」
				const float yy = y2 + 5 + j * 7;
				al_draw_line(x - 6 + j * 3, yy, x + 6 + j * 3, yy + 4, al_map_rgba(90, 160, 210, 140), 2);
			}
		}
	// 正面：圓角的白色面板，上面一條淺淺的面板接縫，左右兩端的側蓋
	al_draw_filled_rounded_rectangle(x1, y1, x2, yb, 9, 9, al_map_rgb(244, 244, 241));
	al_draw_rounded_rectangle(x1, y1, x2, yb, 9, 9, edge, 2);
	al_draw_line(x1 + 12, y1 + h * 0.13f, x2 - 12, y1 + h * 0.13f, al_map_rgb(222, 222, 219), 1.5f);
	al_draw_line(x1 + 8, y1 + 6, x1 + 8, yb - 4, al_map_rgb(225, 225, 222), 1.5f);
	al_draw_line(x2 - 8, y1 + 6, x2 - 8, yb - 4, al_map_rgb(225, 225, 222), 1.5f);
}

/**
 * @brief 坐著的泰迪熊（使用者 2026-12-18 要求重新設計一隻符合遊戲風格的）：正面坐著、左右對稱，
 * 跟房間裡其他物件一樣是平塗色塊加細的深色外框。大頭、圓耳朵、淺色的嘴巴和肚子，兩手垂在身體兩側，
 * 兩隻腳往前伸、腳掌朝玩家，脖子上綁一個紅色蝴蝶結。
 * @details 每個部位用一圈控制點（設計座標，中線 x = 195）連成封閉的 Catmull-Rom 曲線，填色後沿同一條曲線描外框，
 * 輪廓是滑順的線。等比例縮放塞進 a，左右置中，最下面貼著 a 的下緣。
 */
static constexpr float teddy_ref_x = 195, teddy_ref_bottom = 500; // 設計座標裡熊的中線、最下面
static constexpr float teddy_ref_head_top = 40;                    // 中線上頭頂的高度（電池躺的地方）
static constexpr float teddy_ref_hand_bottom = 414;                // 兩手最下面
static float
teddy_scale(const Rectangle &a) { return std::min((a.x2 - a.x1) / 360.0f, (a.y2 - a.y1) / 480.0f); }
static void
draw_teddy_bear_raw(const Rectangle &a) {
	const float cx = (a.x1 + a.x2) / 2, s = teddy_scale(a);
	auto X = [&](float px) { return cx + (px - teddy_ref_x) * s; };
	auto Y = [&](float py) { return a.y2 - (teddy_ref_bottom - py) * s; };
	const ALLEGRO_COLOR fur = al_map_rgb(176, 122, 78), light = al_map_rgb(232, 196, 152);
	const ALLEGRO_COLOR pink = al_map_rgb(236, 160, 150), line = al_map_rgb(92, 58, 34), eye = al_map_rgb(40, 26, 18);
	const ALLEGRO_COLOR bow = al_map_rgb(205, 55, 50), bow_dark = al_map_rgb(150, 35, 32);
	const float lw = std::max(1.5f, 4 * s); // 外框粗細（跟其他物件差不多細）
	// 一圈控制點 → 封閉的 Catmull-Rom 曲線（mirror：左右翻到中線另一邊）
	auto curve = [&](const std::vector<float> &c, bool mirror) {
		const int n = (int)c.size() / 2, seg = 10;
		std::vector<float> out;
		for(int i = 0; i < n; ++i) {
			const float *p0 = &c[2 * ((i + n - 1) % n)], *p1 = &c[2 * i], *p2 = &c[2 * ((i + 1) % n)], *p3 = &c[2 * ((i + 2) % n)];
			for(int k = 0; k < seg; ++k) {
				const float t = (float)k / seg, t2 = t * t, t3 = t2 * t;
				float v[2];
				for(int d = 0; d < 2; ++d)
					v[d] = 0.5f * (2 * p1[d] + (-p0[d] + p2[d]) * t + (2 * p0[d] - 5 * p1[d] + 4 * p2[d] - p3[d]) * t2 +
						(-p0[d] + 3 * p1[d] - 3 * p2[d] + p3[d]) * t3);
				out.push_back(X(mirror ? 2 * teddy_ref_x - v[0] : v[0]));
				out.push_back(Y(v[1]));
			}
		}
		// al_draw_filled_polygon 要逆時針排的點：順時針就反過來
		float area2 = 0;
		for(size_t i = 0; i < out.size(); i += 2) {
			const size_t j = (i + 2) % out.size();
			area2 += out[i] * out[j + 1] - out[j] * out[i + 1];
		}
		if(area2 > 0)
			for(size_t i = 0, j = out.size() - 2; i < j; i += 2, j -= 2) { std::swap(out[i], out[j]); std::swap(out[i + 1], out[j + 1]); }
		return out;
	};
	auto part1 = [&](const std::vector<float> &pts, bool mirror, ALLEGRO_COLOR c, bool outline) {
		const std::vector<float> v = curve(pts, mirror);
		al_draw_filled_polygon(v.data(), (int)v.size() / 2, c);
		if(outline) al_draw_polygon(v.data(), (int)v.size() / 2, ALLEGRO_LINE_JOIN_ROUND, line, lw, 1);
	};
	auto part = [&](std::initializer_list<float> pts, ALLEGRO_COLOR c, bool outline = true) { part1(pts, false, c, outline); };
	auto pair = [&](std::initializer_list<float> pts, ALLEGRO_COLOR c, bool outline = true) { // 左右各一個
		part1(pts, false, c, outline);
		part1(pts, true, c, outline);
	};
	// 耳朵（內側粉紅），畫在頭後面
	pair({82, 66, 104, 36, 140, 32, 162, 58, 150, 96, 112, 104}, fur);
	pair({102, 70, 116, 50, 138, 50, 146, 68, 132, 88, 112, 88}, pink, false);
	// 兩手（使用者 2026-12-18 要求）：粗細一致（沿一條中線往兩邊各推 21），從肩膀往下垂，外側比身體寬一點才看得出是手；
	// 手臂頂端藏在身體裡，外側從肩膀弧線上（104, 258）順著往外下方長出來，肩膀的輪廓才平滑（使用者 2026-12-18 要求）
	// 上半段在身體後面，到中間（arm_cut 以下）換成蓋在身體前面，手掌垂在腳旁邊
	const std::initializer_list<float> arm = {122, 244, 140, 262, 122, 305, 110, 350, 104, 394, 82, 414, 62, 392, 66, 346, 80, 300, 104, 258};
	constexpr float arm_cut = 286; // 腋下（手臂內側的線從這裡開始），使用者 2026-12-18 要求再提高（原本 318）
	// 身體（肩膀加寬，使用者 2026-12-18 要求）、淺色肚子
	const std::initializer_list<float> body = {195, 214, 262, 226, 296, 268, 302, 372, 272, 432, 195, 456, 118, 432, 88, 372, 94, 268, 128, 226};
	// 手（後面那段）和身體共用一條外輪廓（使用者 2026-12-18 要求肩膀只留外面那條線）：
	// 先把兩手和身體的外框都用兩倍粗畫好，再把它們的顏色填上去，裡面重疊的線就被蓋掉，只剩最外面一圈（粗細剛好 lw）
	for(bool mirror : {false, true}) {
		const std::vector<float> v = curve(arm, mirror);
		al_draw_polygon(v.data(), (int)v.size() / 2, ALLEGRO_LINE_JOIN_ROUND, line, lw * 2, 1);
	}
	{
		const std::vector<float> v = curve(body, false);
		al_draw_polygon(v.data(), (int)v.size() / 2, ALLEGRO_LINE_JOIN_ROUND, line, lw * 2, 1);
	}
	pair(arm, fur, false);
	part1(body, false, fur, false);
	part({195, 284, 230, 302, 240, 360, 222, 408, 195, 418, 168, 408, 150, 360, 160, 302}, light, false);
	{ // 下半段再畫一次，只畫 arm_cut 以下（用裁切範圍），蓋在身體前面
		int ox, oy, ow, oh;
		al_get_clipping_rectangle(&ox, &oy, &ow, &oh);
		const int cy = (int)Y(arm_cut);
		if(cy < oy + oh) {
			al_set_clipping_rectangle(ox, std::max(oy, cy), ow, oy + oh - std::max(oy, cy));
			pair(arm, fur);
			al_set_clipping_rectangle(ox, oy, ow, oh);
		}
	}
	if(PS.teddy_cut) { // 剪開後肚子前面破一個洞，跑出一團白色棉花（先畫兩倍粗的外框再填色，只留外面一圈輪廓）
		part({160, 352, 195, 336, 230, 352, 222, 372, 195, 378, 168, 372}, al_map_rgb(70, 44, 26));
		const float cotton[][3] = {{176, 352, 20}, {200, 338, 23}, {224, 354, 19}, {208, 372, 21}, {184, 374, 19}, {196, 356, 22}};
		const ALLEGRO_COLOR cot = al_map_rgb(250, 249, 244), cot_line = al_map_rgb(170, 165, 155);
		for(const auto &c : cotton) al_draw_circle(X(c[0]), Y(c[1]), c[2] * s, cot_line, lw * 1.6f);
		for(const auto &c : cotton) al_draw_filled_circle(X(c[0]), Y(c[1]), c[2] * s, cot);
		al_draw_arc(X(190), Y(350), 9 * s, ALLEGRO_PI * 1.1f, ALLEGRO_PI * 0.6f, al_map_rgb(225, 222, 214), lw * 0.6f); // 棉花的皺褶
		al_draw_arc(X(212), Y(366), 8 * s, ALLEGRO_PI * 1.2f, ALLEGRO_PI * 0.6f, al_map_rgb(225, 222, 214), lw * 0.6f);
	}
	// 兩隻往前伸的腳和腳掌
	pair({108, 404, 160, 392, 188, 430, 182, 480, 142, 500, 96, 494, 74, 460, 84, 422}, fur);
	pair({130, 428, 156, 438, 164, 466, 146, 488, 116, 488, 100, 466, 106, 438}, light);
	pair({112, 426, 120, 418, 128, 426, 120, 434}, light); // 腳掌上的小肉球
	// 頭、嘴巴
	part({195, 40, 256, 52, 292, 100, 294, 160, 266, 210, 195, 232, 124, 210, 96, 160, 98, 100, 134, 52}, fur);
	part({195, 150, 232, 160, 244, 188, 224, 212, 195, 218, 166, 212, 146, 188, 158, 160}, light);
	// 臉頰淡淡的粉紅
	pair({128, 170, 140, 164, 150, 172, 140, 180}, al_map_rgba(236 * 0.45f, 150 * 0.45f, 140 * 0.45f, 255 * 0.45f), false);
	// 眼睛（左上一點白色反光）、鼻子、嘴巴
	for(float ex : {160.0f, 230.0f}) {
		if(PS.teddy_cut) { // 剪開後眼睛變成叉叉
			const float r = 9;
			al_draw_line(X(ex - r), Y(132 - r), X(ex + r), Y(132 + r), eye, lw * 1.1f);
			al_draw_line(X(ex - r), Y(132 + r), X(ex + r), Y(132 - r), eye, lw * 1.1f);
			continue;
		}
		al_draw_filled_circle(X(ex), Y(132), 8.5f * s, eye);
		al_draw_filled_circle(X(ex - 2.5f), Y(129), 2.8f * s, al_map_rgb(255, 255, 255));
	}
	part({180, 168, 195, 164, 210, 168, 204, 180, 195, 184, 186, 180}, eye, false);
	al_draw_line(X(195), Y(184), X(195), Y(196), eye, lw * 0.8f);
	al_draw_arc(X(185), Y(194), 10 * s, ALLEGRO_PI * 0.15f, ALLEGRO_PI * 0.75f, eye, lw * 0.8f);
	al_draw_arc(X(205), Y(194), 10 * s, ALLEGRO_PI * 0.10f, ALLEGRO_PI * 0.75f, eye, lw * 0.8f);
	// 脖子上的紅色蝴蝶結
	part({195, 238, 166, 222, 152, 236, 156, 256, 170, 262, 195, 246}, bow);
	part({195, 238, 224, 222, 238, 236, 234, 256, 220, 262, 195, 246}, bow);
	part({186, 236, 204, 236, 208, 248, 195, 254, 182, 248}, bow_dark);
}

// 畫質（使用者 2026-12-18 要求調高）：先用 4 倍大小畫在一張暫存圖上，再用 mipmap + 線性濾鏡縮小貼上去，
// 等於做了反鋸齒，外框和曲線的邊緣比較平滑。圖只在第一次（或大小變了）時畫一次
static void
draw_teddy_bear(const Rectangle &a) {
	constexpr int ss = 4;
	static ALLEGRO_BITMAP *cache = nullptr;
	static int cw = 0, ch = 0;
	static bool cut = false; // 剪開後要重畫（眼睛、棉花）
	const float pad = 4; // 外框會超出 a 一點點，留邊
	const int w = (int)std::ceil((a.x2 - a.x1 + 2 * pad) * ss), h = (int)std::ceil((a.y2 - a.y1 + 2 * pad) * ss);
	if(!cache || cw != w || ch != h || cut != PS.teddy_cut) {
		cut = PS.teddy_cut;
		if(cache) al_destroy_bitmap(cache);
		const int old_flags = al_get_new_bitmap_flags();
		al_set_new_bitmap_flags(ALLEGRO_MIN_LINEAR | ALLEGRO_MAG_LINEAR | ALLEGRO_MIPMAP);
		cache = al_create_bitmap(w, h);
		al_set_new_bitmap_flags(old_flags);
		cw = w, ch = h;
		if(!cache) { draw_teddy_bear_raw(a); return; }
		ALLEGRO_BITMAP *old_target = al_get_target_bitmap();
		ALLEGRO_TRANSFORM old_t;
		al_copy_transform(&old_t, al_get_current_transform());
		al_set_target_bitmap(cache);
		al_clear_to_color(al_map_rgba(0, 0, 0, 0));
		ALLEGRO_TRANSFORM t;
		al_identity_transform(&t);
		al_use_transform(&t);
		draw_teddy_bear_raw(Rectangle(pad * ss, pad * ss, (pad + a.x2 - a.x1) * ss, (pad + a.y2 - a.y1) * ss));
		al_set_target_bitmap(old_target);
		al_use_transform(&old_t);
	}
	al_draw_scaled_bitmap(cache, 0, 0, w, h, a.x1 - pad, a.y1 - pad, (float)w / ss, (float)h / ss, 0);
}

/**
 * @brief 第 8 面牆上的古典橢圓鏡（使用者 2026-12-18 要求，掛在牆上編號「8」的右下方，當背景裝飾、不能點）。
 * @details 金色的橢圓外框（外圈、一圈小珠子、內圈）、上面一個貝殼形的頂飾和兩個捲草、下面一個小水滴形墜飾，
 * 鏡面是淡淡的灰藍色，中間亮、邊緣暗，左上有兩道斜的反光。(cx, cy) 是鏡面中心，rx、ry 是鏡面的半徑。
 */
static void
draw_oval_mirror_raw(float cx, float cy, float rx, float ry) {
	const ALLEGRO_COLOR gold = al_map_rgb(204, 162, 74), gold_dark = al_map_rgb(122, 86, 34), gold_mid = al_map_rgb(166, 124, 50);
	const ALLEGRO_COLOR gold_light = al_map_rgb(242, 212, 130);
	const float fw = 0.24f * rx; // 外框的寬
	// 牆上的影子
	al_draw_filled_ellipse(cx + 5, cy + 7, rx + fw, ry + fw, al_map_rgba(0, 0, 0, 70));
	// 上面的貝殼頂飾（畫在外框後面，下半被外框蓋住）
	const float ty = cy - ry - fw;
	al_draw_filled_pieslice(cx, ty + fw * 0.6f, fw * 1.7f, ALLEGRO_PI, ALLEGRO_PI, gold);
	al_draw_arc(cx, ty + fw * 0.6f, fw * 1.7f, ALLEGRO_PI, ALLEGRO_PI, gold_dark, 1.5f);
	for(int i = 1; i < 6; ++i) { // 貝殼的放射紋
		const float a = ALLEGRO_PI + ALLEGRO_PI * i / 6;
		al_draw_line(cx, ty + fw * 0.6f, cx + std::cos(a) * fw * 1.6f, ty + fw * 0.6f + std::sin(a) * fw * 1.6f, gold_dark, 1.2f);
	}
	for(int sgn = -1; sgn <= 1; sgn += 2) { // 兩邊的捲草
		const float sx = cx + sgn * fw * 2.3f, sy = ty + fw * 0.9f;
		al_draw_filled_circle(sx, sy, fw * 0.55f, gold);
		al_draw_arc(sx, sy, fw * 0.55f, 0, ALLEGRO_PI * 2, gold_dark, 1.3f);
		al_draw_arc(sx + sgn * fw * 0.1f, sy - fw * 0.05f, fw * 0.28f, sgn > 0 ? ALLEGRO_PI : 0, ALLEGRO_PI * 1.5f, gold_dark, 1.2f);
	}
	// 下面的水滴墜飾
	const float by = cy + ry + fw;
	al_draw_filled_triangle(cx - fw * 0.5f, by - fw * 0.3f, cx + fw * 0.5f, by - fw * 0.3f, cx, by + fw * 1.1f, gold);
	al_draw_filled_circle(cx, by + fw * 0.95f, fw * 0.32f, gold);
	al_draw_circle(cx, by + fw * 0.95f, fw * 0.32f, gold_dark, 1.2f);
	// 外框：外圈、一圈小珠子、內圈
	al_draw_filled_ellipse(cx, cy, rx + fw, ry + fw, gold);
	al_draw_ellipse(cx, cy, rx + fw, ry + fw, gold_dark, 2);
	al_draw_ellipse(cx, cy, rx + fw * 0.82f, ry + fw * 0.82f, gold_light, 1.5f);
	const int beads = 40;
	for(int i = 0; i < beads; ++i) {
		const float a = ALLEGRO_PI * 2 * i / beads;
		const float bx = cx + std::cos(a) * (rx + fw * 0.5f), byy = cy + std::sin(a) * (ry + fw * 0.5f);
		al_draw_filled_circle(bx, byy, fw * 0.17f, gold_light);
		al_draw_circle(bx, byy, fw * 0.17f, gold_mid, 0.8f);
	}
	al_draw_filled_ellipse(cx, cy, rx + fw * 0.2f, ry + fw * 0.2f, gold_mid);
	al_draw_ellipse(cx, cy, rx + fw * 0.2f, ry + fw * 0.2f, gold_dark, 1.5f);
	// 鏡面：中間亮、邊緣暗的漸層（三角形扇形，中心點和外圈不同顏色）
	{
		const int n = 64;
		ALLEGRO_VERTEX v[n + 2];
		v[0] = {cx - rx * 0.15f, cy - ry * 0.2f, 0, 0, 0, al_map_rgb(232, 242, 246)};
		for(int i = 0; i <= n; ++i) {
			const float a = ALLEGRO_PI * 2 * i / n;
			v[i + 1] = {cx + std::cos(a) * rx, cy + std::sin(a) * ry, 0, 0, 0, al_map_rgb(168, 190, 200)};
		}
		al_draw_prim(v, nullptr, nullptr, 0, n + 2, ALLEGRO_PRIM_TRIANGLE_FAN);
	}
	al_draw_ellipse(cx, cy, rx, ry, gold_dark, 1.5f);
	// 左上兩道斜的反光
	al_draw_line(cx - rx * 0.55f, cy - ry * 0.15f, cx - rx * 0.1f, cy - ry * 0.62f, al_map_rgba(255, 255, 255, 190), rx * 0.09f);
	al_draw_line(cx - rx * 0.5f, cy + ry * 0.12f, cx + rx * 0.05f, cy - ry * 0.5f, al_map_rgba(255, 255, 255, 120), rx * 0.04f);
}

/**
 * @brief 古典的方形鏡（使用者 2026-12-18 要求第 4 面數字右下角那面改成方的）：金色的長方形外框（外圈、一圈小珠子、內圈），
 * 四個角各一朵小圓花，上面一個貝殼形頂飾和兩個捲草，鏡面跟橢圓鏡一樣是中間亮、邊緣暗的灰藍色，左上兩道斜的反光。
 * (cx, cy) 是鏡面中心，hw、hh 是鏡面的半寬、半高。
 */
static void
draw_rect_mirror_raw(float cx, float cy, float hw, float hh) {
	const ALLEGRO_COLOR gold = al_map_rgb(204, 162, 74), gold_dark = al_map_rgb(122, 86, 34), gold_mid = al_map_rgb(166, 124, 50);
	const ALLEGRO_COLOR gold_light = al_map_rgb(242, 212, 130);
	const float fw = 0.24f * hw; // 外框的寬（跟橢圓鏡一樣的比例）
	const float x1 = cx - hw, y1 = cy - hh, x2 = cx + hw, y2 = cy + hh;
	al_draw_filled_rectangle(x1 - fw + 5, y1 - fw + 7, x2 + fw + 5, y2 + fw + 7, al_map_rgba(0, 0, 0, 70)); // 牆上的影子
	// 上面的貝殼頂飾和捲草（畫在外框後面）
	const float ty = y1 - fw;
	al_draw_filled_pieslice(cx, ty + fw * 0.6f, fw * 1.7f, ALLEGRO_PI, ALLEGRO_PI, gold);
	al_draw_arc(cx, ty + fw * 0.6f, fw * 1.7f, ALLEGRO_PI, ALLEGRO_PI, gold_dark, 1.5f);
	for(int i = 1; i < 6; ++i) {
		const float a = ALLEGRO_PI + ALLEGRO_PI * i / 6;
		al_draw_line(cx, ty + fw * 0.6f, cx + std::cos(a) * fw * 1.6f, ty + fw * 0.6f + std::sin(a) * fw * 1.6f, gold_dark, 1.2f);
	}
	for(int sgn = -1; sgn <= 1; sgn += 2) {
		const float sx = cx + sgn * fw * 2.3f, sy = ty + fw * 0.6f;
		al_draw_filled_circle(sx, sy, fw * 0.55f, gold);
		al_draw_arc(sx, sy, fw * 0.55f, 0, ALLEGRO_PI * 2, gold_dark, 1.3f);
		al_draw_arc(sx + sgn * fw * 0.1f, sy - fw * 0.05f, fw * 0.28f, sgn > 0 ? ALLEGRO_PI : 0, ALLEGRO_PI * 1.5f, gold_dark, 1.2f);
	}
	// 外框：外圈、一圈小珠子、內圈
	al_draw_filled_rectangle(x1 - fw, y1 - fw, x2 + fw, y2 + fw, gold);
	al_draw_rectangle(x1 - fw, y1 - fw, x2 + fw, y2 + fw, gold_dark, 2);
	al_draw_rectangle(x1 - fw * 0.82f, y1 - fw * 0.82f, x2 + fw * 0.82f, y2 + fw * 0.82f, gold_light, 1.5f);
	const float bx1 = x1 - fw * 0.5f, by1 = y1 - fw * 0.5f, bx2 = x2 + fw * 0.5f, by2 = y2 + fw * 0.5f, step = fw * 0.55f;
	auto bead = [&](float x, float y) {
		al_draw_filled_circle(x, y, fw * 0.17f, gold_light);
		al_draw_circle(x, y, fw * 0.17f, gold_mid, 0.8f);
	};
	const int nx = std::max(2, (int)((bx2 - bx1) / step)), ny = std::max(2, (int)((by2 - by1) / step));
	for(int i = 0; i <= nx; ++i) { const float x = bx1 + (bx2 - bx1) * i / nx; bead(x, by1); bead(x, by2); }
	for(int i = 1; i < ny; ++i) { const float y = by1 + (by2 - by1) * i / ny; bead(bx1, y); bead(bx2, y); }
	al_draw_filled_rectangle(x1 - fw * 0.2f, y1 - fw * 0.2f, x2 + fw * 0.2f, y2 + fw * 0.2f, gold_mid);
	al_draw_rectangle(x1 - fw * 0.2f, y1 - fw * 0.2f, x2 + fw * 0.2f, y2 + fw * 0.2f, gold_dark, 1.5f);
	// 四個角的小圓花
	for(float px : {x1 - fw * 0.5f, x2 + fw * 0.5f})
		for(float py : {y1 - fw * 0.5f, y2 + fw * 0.5f}) {
			al_draw_filled_circle(px, py, fw * 0.48f, gold);
			al_draw_circle(px, py, fw * 0.48f, gold_dark, 1.3f);
			al_draw_filled_circle(px, py, fw * 0.2f, gold_light);
		}
	// 鏡面：中間亮、邊緣暗（中心一個點、外圈沿著長方形一圈）
	{
		const ALLEGRO_COLOR in = al_map_rgb(232, 242, 246), out = al_map_rgb(168, 190, 200);
		const float ccx = cx - hw * 0.15f, ccy = cy - hh * 0.2f;
		ALLEGRO_VERTEX v[6] = {
			{ccx, ccy, 0, 0, 0, in}, {x1, y1, 0, 0, 0, out}, {x2, y1, 0, 0, 0, out},
			{x2, y2, 0, 0, 0, out}, {x1, y2, 0, 0, 0, out}, {x1, y1, 0, 0, 0, out},
		};
		al_draw_prim(v, nullptr, nullptr, 0, 6, ALLEGRO_PRIM_TRIANGLE_FAN);
	}
	// 鏡子裡一個淡淡的、模糊的手掌陰影（使用者 2026-12-18 要求）：先把整隻手用不透明的顏色畫在一張暫存圖上，再半透明地貼上去，
	// 手指和手掌重疊的地方才不會比較深
	{
		const int bw = (int)std::ceil(hw * 2), bh = (int)std::ceil(hh * 2);
		ALLEGRO_BITMAP *hand = al_create_bitmap(bw, bh);
		if(hand) {
			ALLEGRO_BITMAP *old_target = al_get_target_bitmap();
			ALLEGRO_TRANSFORM old_t, t;
			al_copy_transform(&old_t, al_get_current_transform());
			al_set_target_bitmap(hand);
			al_identity_transform(&t);
			al_use_transform(&t);
			al_clear_to_color(al_map_rgba(0, 0, 0, 0));
			const float k = hw * 0.62f, hx = hw * 1.05f, hy = hh * 1.12f; // 手的大小、手掌中心（在暫存圖裡）
			const ALLEGRO_COLOR c = al_map_rgb(255, 255, 255);
			auto finger = [&](float x1, float y1, float x2, float y2, float th) {
				al_draw_line(hx + x1 * k, hy + y1 * k, hx + x2 * k, hy + y2 * k, c, th * k);
				al_draw_filled_circle(hx + x1 * k, hy + y1 * k, th * k / 2, c);
				al_draw_filled_circle(hx + x2 * k, hy + y2 * k, th * k / 2, c);
			};
			al_draw_filled_ellipse(hx, hy + 0.08f * k, 0.4f * k, 0.46f * k, c);         // 手掌
			finger(-0.27f, -0.2f, -0.36f, -0.78f, 0.17f);                                 // 食指
			finger(-0.09f, -0.24f, -0.12f, -0.92f, 0.18f);                                // 中指
			finger(0.09f, -0.22f, 0.13f, -0.86f, 0.17f);                                  // 無名指
			finger(0.26f, -0.15f, 0.37f, -0.64f, 0.15f);                                  // 小指
			finger(-0.33f, 0.18f, -0.72f, -0.16f, 0.2f);                                  // 大拇指
			finger(0, 0.42f, 0, 0.7f, 0.5f);                                              // 一點點手腕
			al_set_target_bitmap(old_target);
			al_use_transform(&old_t);
			const float ox = cx - hw * 1.05f + hw * 0.1f, oy = cy - hh * 1.12f + hh * 0.15f; // 手掌中心在鏡面偏右下
			// 模糊：同一隻手往周圍兩圈不同方向各偏一點點、很淡地貼很多次，疊起來中間比較深、邊緣慢慢變淡（使用者要求再淡、再模糊一點）
			const float A = 0.022f;
			auto put = [&](float dx, float dy) {
				al_draw_tinted_bitmap(hand, al_map_rgba_f(0.1f * A, 0.12f * A, 0.15f * A, A), ox + dx, oy + dy, 0);
			};
			put(0, 0);
			for(float r : {k * 0.035f, k * 0.075f})
				for(int i = 0; i < 8; ++i) put(std::cos(ALLEGRO_PI * i / 4 + r) * r, std::sin(ALLEGRO_PI * i / 4 + r) * r);
			al_destroy_bitmap(hand);
		}
	}
	al_draw_rectangle(x1, y1, x2, y2, gold_dark, 1.5f);
	al_draw_line(cx - hw * 0.6f, cy - hh * 0.1f, cx - hw * 0.1f, cy - hh * 0.65f, al_map_rgba(255, 255, 255, 190), hw * 0.09f);
	al_draw_line(cx - hw * 0.55f, cy + hh * 0.15f, cx + hw * 0.05f, cy - hh * 0.55f, al_map_rgba(255, 255, 255, 120), hw * 0.04f);
}

// 畫質：跟泰迪熊一樣先用 4 倍大小畫在暫存圖上再縮小（反鋸齒）。每種大小、樣式各存一張，只畫一次
// raw(中心 x, 中心 y, 放大倍數) 要畫在 (cx, cy) 周圍 ±hw、±hh 的範圍裡
static void
draw_wall_mirror_cached(const std::string &key, float cx, float cy, float hw, float hh,
	const std::function<void(float, float, float)> &raw) {
	constexpr int ss = 4;
	static std::map<std::string, ALLEGRO_BITMAP *> caches;
	const int w = (int)std::ceil(hw * 2 * ss), h = (int)std::ceil(hh * 2 * ss);
	ALLEGRO_BITMAP *&cache = caches[key];
	if(!cache) {
		const int old_flags = al_get_new_bitmap_flags();
		al_set_new_bitmap_flags(ALLEGRO_MIN_LINEAR | ALLEGRO_MAG_LINEAR | ALLEGRO_MIPMAP);
		cache = al_create_bitmap(w, h);
		al_set_new_bitmap_flags(old_flags);
		if(!cache) { raw(cx, cy, 1); return; }
		ALLEGRO_BITMAP *old_target = al_get_target_bitmap();
		ALLEGRO_TRANSFORM old_t, t;
		al_copy_transform(&old_t, al_get_current_transform());
		al_set_target_bitmap(cache);
		al_clear_to_color(al_map_rgba(0, 0, 0, 0));
		al_identity_transform(&t);
		al_use_transform(&t);
		raw(hw * ss, hh * ss, ss);
		al_set_target_bitmap(old_target);
		al_use_transform(&old_t);
	}
	al_draw_scaled_bitmap(cache, 0, 0, w, h, cx - hw, cy - hh, hw * 2, hh * 2, 0);
}

static void
draw_oval_mirror(float cx, float cy, float rx, float ry) {
	const float hw = rx * 1.45f + 8, hh = ry + rx * 0.24f * 3.2f + 8; // 外框、頂飾、墜飾、影子都包進去
	draw_wall_mirror_cached("oval" + std::to_string((int)rx) + "x" + std::to_string((int)ry), cx, cy, hw, hh,
		[rx, ry](float x, float y, float s) { draw_oval_mirror_raw(x, y, rx * s, ry * s); });
}

/**
 * @brief 古典的方形空畫框（使用者 2026-12-18 要求，第 3 面數字右邊，裡面沒有畫）：只畫金色的框，中間是空的、看得到後面的壁紙。
 * @details 框分三圈（外圈金色、一圈小珠子、內圈深一點的斜面），四個角各一朵小圓花、四邊中間各一個小葉飾；
 * 框裡面的上緣和左緣有一點陰影，看起來框是有厚度的。(cx, cy) 是中心，hi 是中間空洞的半邊長，fw 是框寬。
 */
static void
draw_empty_frame_raw(float cx, float cy, float hx, float hy, float fw) {
	// hx、hy：中間空洞的半寬、半高（第 3 面是正方形，第 2 面掛名畫是長方形）
	const ALLEGRO_COLOR gold = al_map_rgb(204, 162, 74), gold_dark = al_map_rgb(122, 86, 34), gold_mid = al_map_rgb(166, 124, 50);
	const ALLEGRO_COLOR gold_light = al_map_rgb(242, 212, 130);
	// 一圈框（四個梯形，角是斜接的）：內緣離中心 (hx + a, hy + a)、外緣 (hx + b, hy + b)
	auto ring = [&](float a, float b, float dx, float dy, ALLEGRO_COLOR c) {
		const float X1 = cx + dx, Y1 = cy + dy, ax = hx + a, ay = hy + a, bx = hx + b, by = hy + b;
		const float q[4][8] = {
			{X1 - bx, Y1 - by, X1 + bx, Y1 - by, X1 + ax, Y1 - ay, X1 - ax, Y1 - ay},
			{X1 + bx, Y1 - by, X1 + bx, Y1 + by, X1 + ax, Y1 + ay, X1 + ax, Y1 - ay},
			{X1 + bx, Y1 + by, X1 - bx, Y1 + by, X1 - ax, Y1 + ay, X1 + ax, Y1 + ay},
			{X1 - bx, Y1 + by, X1 - bx, Y1 - by, X1 - ax, Y1 - ay, X1 - ax, Y1 + ay},
		};
		for(const auto &v : q) {
			al_draw_filled_triangle(v[0], v[1], v[2], v[3], v[4], v[5], c);
			al_draw_filled_triangle(v[0], v[1], v[4], v[5], v[6], v[7], c);
		}
	};
	auto rect = [&](float off, ALLEGRO_COLOR c, float t) { al_draw_rectangle(cx - hx - off, cy - hy - off, cx + hx + off, cy + hy + off, c, t); };
	ring(0, fw, 5, 7, al_map_rgba(0, 0, 0, 70));          // 牆上的影子
	ring(0, fw * 0.35f, 0, 0, al_map_rgba(0, 0, 0, 60));  // 框裡面一圈淡淡的陰影（框的厚度）
	ring(fw * 0.2f, fw, 0, 0, gold);                      // 外圈
	ring(0, fw * 0.2f, 0, 0, gold_mid);                   // 內圈斜面
	rect(fw, gold_dark, 2);
	rect(fw * 0.82f, gold_light, 1.5f);
	rect(fw * 0.2f, gold_dark, 1.3f);
	rect(0, gold_dark, 1.5f);
	// 一圈小珠子（在外圈中間）
	const float bx = hx + fw * 0.6f, by = hy + fw * 0.6f, step = fw * 0.5f;
	auto bead = [&](float x, float y) {
		al_draw_filled_circle(x, y, fw * 0.12f, gold_light);
		al_draw_circle(x, y, fw * 0.12f, gold_mid, 0.8f);
	};
	const int nx = std::max(4, (int)(2 * bx / step)), ny = std::max(4, (int)(2 * by / step));
	for(int i = 0; i <= nx; ++i) { const float x = cx - bx + 2 * bx * i / nx; bead(x, cy - by); bead(x, cy + by); }
	for(int i = 1; i < ny; ++i) { const float y = cy - by + 2 * by * i / ny; bead(cx - bx, y); bead(cx + bx, y); }
	// 四邊中間的小葉飾
	for(int d = 0; d < 4; ++d) {
		const bool vert = d % 2 == 1; // 左右兩邊
		const float px = cx + (d == 1 ? bx : d == 3 ? -bx : 0), py = cy + (d == 0 ? -by : d == 2 ? by : 0);
		const float rx = vert ? fw * 0.3f : fw * 0.55f, ry = vert ? fw * 0.55f : fw * 0.3f;
		al_draw_filled_ellipse(px, py, rx, ry, gold);
		al_draw_ellipse(px, py, rx, ry, gold_dark, 1.2f);
		al_draw_filled_circle(px, py, fw * 0.14f, gold_light);
	}
	// 四個角的小圓花
	for(float px : {cx - bx, cx + bx})
		for(float py : {cy - by, cy + by}) {
			al_draw_filled_circle(px, py, fw * 0.42f, gold);
			al_draw_circle(px, py, fw * 0.42f, gold_dark, 1.3f);
			for(int i = 0; i < 6; ++i) {
				const float a = ALLEGRO_PI * 2 * i / 6;
				al_draw_filled_circle(px + std::cos(a) * fw * 0.22f, py + std::sin(a) * fw * 0.22f, fw * 0.09f, gold_light);
			}
			al_draw_filled_circle(px, py, fw * 0.1f, gold_dark);
		}
}

static void
draw_empty_frame(float cx, float cy, float hx, float hy, float fw) {
	draw_wall_mirror_cached("frame" + std::to_string((int)hx) + "x" + std::to_string((int)hy) + "x" + std::to_string((int)fw), cx, cy,
		hx + fw + 10, hy + fw + 10, [hx, hy, fw](float x, float y, float s) { draw_empty_frame_raw(x, y, hx * s, hy * s, fw * s); });
}

/**
 * @brief 破掉的古典橢圓鏡（使用者 2026-12-18 要求，第 6 面數字左下角）：跟其他鏡子不同樣式的銅框
 * （外圈、一圈斜紋的麻繩紋、內圈，上面一束月桂葉頂飾，下面一顆小橡實墜飾，銅上有一點綠色銅鏽），
 * 鏡面幾乎碎光了，露出深色的木頭背板，只剩四片碎鏡還卡在框邊上，碎片上還有幾道裂縫。
 */
static void
draw_broken_oval_mirror_raw(float cx, float cy, float rx, float ry) {
	const ALLEGRO_COLOR bronze = al_map_rgb(176, 112, 62), dark = al_map_rgb(86, 50, 26), mid = al_map_rgb(138, 84, 44);
	const ALLEGRO_COLOR light = al_map_rgb(224, 164, 104), patina = al_map_rgba(60, 98, 84, 150);
	const float fw = 0.22f * rx;
	auto pt = [&](float a, float k, float &x, float &y) { x = cx + std::cos(a) * rx * k; y = cy + std::sin(a) * ry * k; };
	al_draw_filled_ellipse(cx + 5, cy + 7, rx + fw, ry + fw, al_map_rgba(0, 0, 0, 70)); // 牆上的影子
	// 下面的小橡實墜飾
	const float by = cy + ry + fw * 1.05f;
	al_draw_filled_ellipse(cx, by + fw * 0.35f, fw * 0.32f, fw * 0.45f, mid);
	al_draw_ellipse(cx, by + fw * 0.35f, fw * 0.32f, fw * 0.45f, dark, 1.2f);
	al_draw_filled_ellipse(cx, by, fw * 0.4f, fw * 0.22f, bronze);
	al_draw_ellipse(cx, by, fw * 0.4f, fw * 0.22f, dark, 1.2f);
	// 外框：外圈、麻繩紋、內圈
	al_draw_filled_ellipse(cx, cy, rx + fw, ry + fw, bronze);
	al_draw_ellipse(cx, cy, rx + fw, ry + fw, dark, 2);
	al_draw_ellipse(cx, cy, rx + fw * 0.85f, ry + fw * 0.85f, light, 1.2f);
	{
		const int n = std::max(24, (int)((rx + ry) * 0.5f));
		for(int i = 0; i < n; ++i) {
			const float a = ALLEGRO_PI * 2 * i / n, a2 = a + ALLEGRO_PI * 2 / n * 0.9f;
			float x1, y1, x2, y2;
			pt(a, 1 + fw * 0.25f / rx, x1, y1);
			pt(a2, 1 + fw * 0.7f / rx, x2, y2);
			al_draw_line(x1, y1, x2, y2, dark, 1.4f);
		}
	}
	al_draw_ellipse(cx, cy, rx + fw * 0.22f, ry + fw * 0.22f, dark, 1.2f);
	// 幾塊綠色銅鏽
	for(float a : {2.4f, 4.0f, 5.6f, 0.9f}) {
		float x, y;
		pt(a, 1 + fw * 0.5f / rx, x, y);
		al_draw_filled_ellipse(x, y, fw * 0.35f, fw * 0.2f, patina);
	}
	// 上面的月桂葉頂飾（一束往兩邊張開的葉子，中間一個小圓結），畫在外框前面、坐在框的上緣
	const float ty = cy - ry - fw * 1.3f;
	for(int sgn = -1; sgn <= 1; sgn += 2)
		for(int k = 0; k < 4; ++k) {
			const float a = -ALLEGRO_PI / 2 + sgn * (0.35f + k * 0.32f), d = fw * (0.9f + k * 0.35f);
			const float lx = cx + std::cos(a) * d, ly = ty + fw * 0.6f + std::sin(a) * d * 0.7f;
			ALLEGRO_TRANSFORM t, old;
			al_copy_transform(&old, al_get_current_transform());
			al_identity_transform(&t);
			al_rotate_transform(&t, a + ALLEGRO_PI / 2);
			al_translate_transform(&t, lx, ly);
			al_compose_transform(&t, &old);
			al_use_transform(&t);
			al_draw_filled_ellipse(0, 0, fw * 0.28f, fw * 0.6f, bronze);
			al_draw_ellipse(0, 0, fw * 0.28f, fw * 0.6f, dark, 1.2f);
			al_draw_line(0, -fw * 0.5f, 0, fw * 0.5f, mid, 1);
			al_use_transform(&old);
		}
	al_draw_filled_circle(cx, ty + fw * 0.5f, fw * 0.4f, bronze);
	al_draw_circle(cx, ty + fw * 0.5f, fw * 0.4f, dark, 1.3f);
	al_draw_filled_circle(cx - fw * 0.1f, ty + fw * 0.4f, fw * 0.13f, light);
	// 背板：深色木頭，幾條直的木紋
	al_draw_filled_ellipse(cx, cy, rx, ry, al_map_rgb(54, 40, 30));
	for(int k = -3; k <= 3; ++k) {
		const float x = cx + rx * 0.25f * k, hy = ry * std::sqrt(std::max(0.0f, 1 - (0.25f * k) * (0.25f * k)));
		al_draw_line(x, cy - hy + 2, x, cy + hy - 2, al_map_rgb(44, 32, 24), 1.2f);
	}
	// 剩下的四片碎鏡：沿著框邊的一段弧 + 往中間的鋸齒狀斷口
	struct Shard { float a1, a2; std::vector<std::pair<float, float>> inner; }; // inner：(角度, 半徑比例)，從 a2 往回到 a1
	const Shard shards[4] = {
		{3.30f, 4.55f, {{4.40f, 0.55f}, {4.05f, 0.30f}, {3.75f, 0.50f}, {3.45f, 0.42f}}},
		{5.75f, 6.80f, {{6.55f, 0.62f}, {6.20f, 0.45f}, {5.95f, 0.70f}}},
		{1.20f, 2.05f, {{1.95f, 0.72f}, {1.62f, 0.52f}, {1.35f, 0.78f}}},
		{2.55f, 2.95f, {{2.85f, 0.80f}, {2.70f, 0.68f}}},
	};
	for(const Shard &sh : shards) {
		std::vector<float> xs, ys;
		for(int k = 0; k <= 8; ++k) { float x, y; pt(sh.a1 + (sh.a2 - sh.a1) * k / 8, 1, x, y); xs.push_back(x); ys.push_back(y); }
		for(const auto &q : sh.inner) { float x, y; pt(q.first, q.second, x, y); xs.push_back(x); ys.push_back(y); }
		float mx = 0, my = 0;
		for(size_t k = 0; k < xs.size(); ++k) { mx += xs[k]; my += ys[k]; }
		mx /= xs.size(); my /= ys.size();
		const ALLEGRO_COLOR edge = al_map_rgb(170, 192, 202), center = al_map_rgb(222, 234, 240);
		std::vector<ALLEGRO_VERTEX> v;
		v.push_back({mx, my, 0, 0, 0, center});
		for(size_t k = 0; k <= xs.size(); ++k) v.push_back({xs[k % xs.size()], ys[k % ys.size()], 0, 0, 0, edge});
		al_draw_prim(v.data(), nullptr, nullptr, 0, (int)v.size(), ALLEGRO_PRIM_TRIANGLE_FAN);
		for(size_t k = 0; k < xs.size(); ++k) {
			const size_t n2 = (k + 1) % xs.size();
			al_draw_line(xs[k], ys[k], xs[n2], ys[n2], al_map_rgb(92, 108, 116), 1.3f);
		}
		// 碎片上的一道反光和一道裂縫
		al_draw_line(mx * 0.6f + xs[2] * 0.4f, my * 0.6f + ys[2] * 0.4f, mx * 0.7f + xs[6] * 0.3f, my * 0.7f + ys[6] * 0.3f,
			al_map_rgba(255, 255, 255, 170), rx * 0.03f);
		al_draw_line(xs[4], ys[4], mx * 0.5f + xs.back() * 0.5f, my * 0.5f + ys.back() * 0.5f, al_map_rgb(92, 108, 116), 1);
	}
	al_draw_ellipse(cx, cy, rx, ry, dark, 1.5f);
}

static void
draw_broken_oval_mirror(float cx, float cy, float rx, float ry) {
	const float hw = rx * 1.45f + 8, hh = ry + rx * 0.22f * 3.4f + 8;
	draw_wall_mirror_cached("broken" + std::to_string((int)rx) + "x" + std::to_string((int)ry), cx, cy, hw, hh,
		[rx, ry](float x, float y, float s) { draw_broken_oval_mirror_raw(x, y, rx * s, ry * s); });
}

/**
 * @brief 木頭畫框（使用者 2026-12-18 要求，第 3 面的海盜船長畫用）：四邊是斜接的木條，上、左兩邊受光比較亮，下、右兩邊比較暗，
 * 每邊有幾條順著木條方向的木紋，內緣一圈深色的凹邊。(cx, cy) 是中心，hx、hy 是畫的半寬、半高，fw 是框寬。
 */
static void
draw_wood_frame_raw(float cx, float cy, float hx, float hy, float fw) {
	const ALLEGRO_COLOR dark = al_map_rgb(62, 36, 18);
	const ALLEGRO_COLOR side_col[4] = {al_map_rgb(150, 96, 54), al_map_rgb(112, 68, 36), al_map_rgb(100, 60, 30), al_map_rgb(138, 86, 46)}; // 上、右、下、左
	const float ax = hx, ay = hy, bx = hx + fw, by = hy + fw;
	const float q[4][8] = {
		{cx - bx, cy - by, cx + bx, cy - by, cx + ax, cy - ay, cx - ax, cy - ay},
		{cx + bx, cy - by, cx + bx, cy + by, cx + ax, cy + ay, cx + ax, cy - ay},
		{cx + bx, cy + by, cx - bx, cy + by, cx - ax, cy + ay, cx + ax, cy + ay},
		{cx - bx, cy + by, cx - bx, cy - by, cx - ax, cy - ay, cx - ax, cy + ay},
	};
	al_draw_filled_rectangle(cx - bx + 5, cy - by + 7, cx + bx + 5, cy + by + 7, al_map_rgba(0, 0, 0, 70)); // 牆上的影子
	for(int d = 0; d < 4; ++d) {
		const float *v = q[d];
		al_draw_filled_triangle(v[0], v[1], v[2], v[3], v[4], v[5], side_col[d]);
		al_draw_filled_triangle(v[0], v[1], v[4], v[5], v[6], v[7], side_col[d]);
		// 木紋：在木條上幾條平行於邊、長短不一的線
		for(int k = 1; k <= 4; ++k) {
			const float t = k / 5.0f, j = (k % 2) * 0.12f;
			const float x1 = v[0] + (v[6] - v[0]) * t, y1 = v[1] + (v[7] - v[1]) * t;
			const float x2 = v[2] + (v[4] - v[2]) * t, y2 = v[3] + (v[5] - v[3]) * t;
			al_draw_line(x1 + (x2 - x1) * (0.12f + j), y1 + (y2 - y1) * (0.12f + j), x1 + (x2 - x1) * (0.88f - j), y1 + (y2 - y1) * (0.88f - j),
				al_map_rgba(40, 22, 10, 60), 1);
		}
		al_draw_line(v[0], v[1], v[4], v[5], dark, 1.2f); // 斜接的縫
	}
	al_draw_rectangle(cx - bx, cy - by, cx + bx, cy + by, dark, 2);
	al_draw_rectangle(cx - bx + fw * 0.15f, cy - by + fw * 0.15f, cx + bx - fw * 0.15f, cy + by - fw * 0.15f, al_map_rgba(60, 46, 34, 60), 1.2f);
	al_draw_rectangle(cx - ax - fw * 0.12f, cy - ay - fw * 0.12f, cx + ax + fw * 0.12f, cy + ay + fw * 0.12f, dark, fw * 0.24f); // 內緣的凹邊
}

/*
 * 各種樣式的裝飾鏡（使用者 2026-12-18 要求在牆上還空的地方隨機加上不同樣式的鏡子，都是背景、不能點）。
 * 每種都用 4 倍大小畫在暫存圖上再縮小（draw_wall_mirror_cached），r 是鏡面的半徑（或半寬）。
 */
// 凸多邊形的頂點（n 邊、半徑 r、轉 rot）
static std::vector<float>
mirror_poly(float cx, float cy, int n, float r, float rot) {
	std::vector<float> v;
	for(int i = 0; i < n; ++i) {
		const float a = rot + ALLEGRO_PI * 2 * i / n;
		v.push_back(cx + std::cos(a) * r);
		v.push_back(cy + std::sin(a) * r);
	}
	return v;
}
// 填滿凸多邊形（從中心畫扇形，不用管頂點順序），可以給中心和邊緣不同顏色做漸層
static void
mirror_fill(const std::vector<float> &v, float mx, float my, ALLEGRO_COLOR in, ALLEGRO_COLOR out) {
	std::vector<ALLEGRO_VERTEX> vs;
	vs.push_back({mx, my, 0, 0, 0, in});
	for(size_t k = 0; k <= v.size() / 2; ++k) vs.push_back({v[(2 * k) % v.size()], v[(2 * k + 1) % v.size()], 0, 0, 0, out});
	al_draw_prim(vs.data(), nullptr, nullptr, 0, (int)vs.size(), ALLEGRO_PRIM_TRIANGLE_FAN);
}
static void
mirror_outline(const std::vector<float> &v, ALLEGRO_COLOR c, float th) {
	al_draw_polygon(v.data(), (int)v.size() / 2, ALLEGRO_LINE_JOIN_ROUND, c, th, 1);
}
// 鏡面：中間亮、邊緣暗，左上兩道斜的反光（反光在中心 0.56r 以內，任何凸的鏡面都包得住）
static void
mirror_glass(const std::vector<float> &v, float cx, float cy, float r) {
	mirror_fill(v, cx - r * 0.15f, cy - r * 0.2f, al_map_rgb(232, 242, 246), al_map_rgb(168, 190, 200));
	al_draw_line(cx - r * 0.55f, cy - r * 0.05f, cx - r * 0.1f, cy - r * 0.55f, al_map_rgba(190, 190, 190, 190), r * 0.08f);
	al_draw_line(cx - r * 0.42f, cy + r * 0.12f, cx + r * 0.05f, cy - r * 0.4f, al_map_rgba(120, 120, 120, 120), r * 0.035f);
}
static const ALLEGRO_COLOR mg_gold = al_map_rgb(204, 162, 74), mg_gold_dark = al_map_rgb(122, 86, 34), mg_gold_light = al_map_rgb(242, 212, 130);

// 太陽鏡：圓鏡外面一圈長短交錯的金色光芒，長的尖端有小金珠
static void
draw_sunburst_mirror_raw(float cx, float cy, float r) {
	al_draw_filled_circle(cx + 5, cy + 7, r * 1.25f, al_map_rgba(0, 0, 0, 60));
	for(int i = 0; i < 32; ++i) {
		const float a = ALLEGRO_PI * 2 * i / 32, L = r * (i % 2 == 0 ? 1.9f : 1.5f), w = r * (i % 2 == 0 ? 0.09f : 0.06f);
		const float ca = std::cos(a), sa = std::sin(a), bx = cx + ca * r * 1.1f, by = cy + sa * r * 1.1f;
		al_draw_filled_triangle(bx - sa * w, by + ca * w, bx + sa * w, by - ca * w, cx + ca * L, cy + sa * L, mg_gold);
		al_draw_triangle(bx - sa * w, by + ca * w, bx + sa * w, by - ca * w, cx + ca * L, cy + sa * L, mg_gold_dark, 0.8f);
		if(i % 2 == 0) {
			al_draw_filled_circle(cx + ca * L, cy + sa * L, r * 0.07f, mg_gold_light);
			al_draw_circle(cx + ca * L, cy + sa * L, r * 0.07f, mg_gold_dark, 0.8f);
		}
	}
	al_draw_filled_circle(cx, cy, r * 1.18f, mg_gold);
	al_draw_circle(cx, cy, r * 1.18f, mg_gold_dark, 1.5f);
	al_draw_circle(cx, cy, r * 1.09f, mg_gold_light, 1.5f);
	mirror_glass(mirror_poly(cx, cy, 64, r, 0), cx, cy, r);
	al_draw_circle(cx, cy, r, mg_gold_dark, 1.5f);
}
// 八角銀框鏡：外圈銀色、斜面一圈比較亮，斜面上有從角落拉到內角的稜線
static void
draw_octagon_mirror_raw(float cx, float cy, float r) {
	const float rot = ALLEGRO_PI / 8;
	const ALLEGRO_COLOR dark = al_map_rgb(88, 92, 100);
	const std::vector<float> o = mirror_poly(cx, cy, 8, r * 1.32f, rot), b = mirror_poly(cx, cy, 8, r * 1.16f, rot), g = mirror_poly(cx, cy, 8, r, rot);
	mirror_fill(mirror_poly(cx + 5, cy + 7, 8, r * 1.32f, rot), cx + 5, cy + 7, al_map_rgba(0, 0, 0, 60), al_map_rgba(0, 0, 0, 60));
	mirror_fill(o, cx, cy, al_map_rgb(184, 188, 196), al_map_rgb(184, 188, 196));
	mirror_fill(b, cx, cy, al_map_rgb(222, 225, 232), al_map_rgb(205, 208, 216));
	for(size_t k = 0; k < o.size(); k += 2) {
		al_draw_line(o[k], o[k + 1], g[k], g[k + 1], dark, 1);
		al_draw_filled_circle(o[k] * 0.88f + g[k] * 0.12f, o[k + 1] * 0.88f + g[k + 1] * 0.12f, r * 0.045f, al_map_rgb(240, 242, 246));
	}
	mirror_outline(o, dark, 1.8f);
	mirror_outline(b, al_map_rgb(150, 154, 162), 1);
	mirror_glass(g, cx, cy, r);
	mirror_outline(g, dark, 1.5f);
}
// 拱形木框鏡：下面方、上面半圓的拱門形，深胡桃木框，頂端一塊淺色木雕拱心石
static std::vector<float>
arch_pts(float cx, float cy, float hw, float hh, float d) {
	std::vector<float> v = {cx - hw - d, cy + hh + d, cx + hw + d, cy + hh + d};
	const float acy = cy - hh + hw;
	for(int i = 0; i <= 32; ++i) {
		const float a = -ALLEGRO_PI * i / 32;
		v.push_back(cx + std::cos(a) * (hw + d));
		v.push_back(acy + std::sin(a) * (hw + d));
	}
	return v;
}
static void
draw_arch_mirror_raw(float cx, float cy, float hw, float hh) {
	const ALLEGRO_COLOR dark = al_map_rgb(54, 32, 16);
	const float d = hw * 0.3f;
	mirror_fill(arch_pts(cx + 5, cy + 7, hw, hh, d), cx + 5, cy + 7, al_map_rgba(0, 0, 0, 60), al_map_rgba(0, 0, 0, 60));
	const std::vector<float> o = arch_pts(cx, cy, hw, hh, d), m = arch_pts(cx, cy, hw, hh, d * 0.55f), g = arch_pts(cx, cy, hw, hh, 0);
	mirror_fill(o, cx, cy, al_map_rgb(96, 58, 32), al_map_rgb(96, 58, 32));
	mirror_fill(m, cx, cy, al_map_rgb(134, 86, 50), al_map_rgb(118, 74, 42));
	mirror_outline(o, dark, 1.8f);
	mirror_outline(m, dark, 1);
	mirror_glass(g, cx, cy, hw);
	mirror_outline(g, dark, 1.5f);
	const float ty = cy - hh - d; // 拱心石
	const std::vector<float> ks = {cx - hw * 0.16f, ty - hw * 0.12f, cx + hw * 0.16f, ty - hw * 0.12f, cx + hw * 0.1f, ty + d * 1.1f, cx - hw * 0.1f, ty + d * 1.1f};
	mirror_fill(ks, cx, ty + d * 0.4f, al_map_rgb(176, 124, 76), al_map_rgb(150, 102, 60));
	mirror_outline(ks, dark, 1.3f);
	// 兩邊底下各一個小木頭托座
	for(int sgn = -1; sgn <= 1; sgn += 2) {
		const float x = cx + sgn * (hw + d * 0.5f), y = cy + hh + d;
		al_draw_filled_rectangle(x - d * 0.6f, y, x + d * 0.6f, y + d * 0.5f, al_map_rgb(118, 74, 42));
		al_draw_rectangle(x - d * 0.6f, y, x + d * 0.6f, y + d * 0.5f, dark, 1.2f);
	}
}
// 六角鐵框鏡：黑色鐵框，六個角有銀色鉚釘，上面兩條細鍊子掛在一個小鉤子上
static void
draw_hexagon_mirror_raw(float cx, float cy, float r) {
	const std::vector<float> o = mirror_poly(cx, cy, 6, r * 1.25f, 0), b = mirror_poly(cx, cy, 6, r * 1.12f, 0), g = mirror_poly(cx, cy, 6, r, 0);
	const ALLEGRO_COLOR iron = al_map_rgb(44, 44, 50), chain = al_map_rgb(70, 70, 78);
	const float hx = cx, hy = cy - r * 1.62f;
	for(int k : {2, 1}) { // 上面兩個角（-120°、-60° 那兩個點 = 第 4、5 個頂點）
		const float x = o[(k + 3) * 2], y = o[(k + 3) * 2 + 1];
		for(int i = 0; i < 7; ++i) { // 一節一節的小鍊環
			const float t = (i + 0.5f) / 7;
			al_draw_ellipse(x + (hx - x) * t, y + (hy - y) * t, r * 0.04f, r * 0.06f, chain, 1.2f);
		}
	}
	al_draw_filled_circle(hx, hy, r * 0.07f, al_map_rgb(150, 150, 158));
	mirror_fill(mirror_poly(cx + 5, cy + 7, 6, r * 1.25f, 0), cx + 5, cy + 7, al_map_rgba(0, 0, 0, 60), al_map_rgba(0, 0, 0, 60));
	mirror_fill(o, cx, cy, iron, iron);
	mirror_fill(b, cx, cy, al_map_rgb(72, 72, 80), al_map_rgb(62, 62, 70));
	mirror_outline(o, al_map_rgb(20, 20, 24), 1.8f);
	const std::vector<float> rv = mirror_poly(cx, cy, 6, r * 1.185f, 0);
	for(size_t k = 0; k < rv.size(); k += 2) {
		al_draw_filled_circle(rv[k], rv[k + 1], r * 0.055f, al_map_rgb(196, 198, 204));
		al_draw_circle(rv[k], rv[k + 1], r * 0.055f, al_map_rgb(30, 30, 34), 0.8f);
	}
	mirror_glass(g, cx, cy, r);
	mirror_outline(g, al_map_rgb(20, 20, 24), 1.5f);
}
// 舷窗鏡：像船上的圓窗，厚厚的黃銅框，一圈八顆螺栓
static void
draw_porthole_mirror_raw(float cx, float cy, float r) {
	const ALLEGRO_COLOR dark = al_map_rgb(96, 62, 20);
	al_draw_filled_circle(cx + 5, cy + 7, r * 1.36f, al_map_rgba(0, 0, 0, 60));
	al_draw_filled_circle(cx, cy, r * 1.36f, al_map_rgb(192, 142, 60));
	al_draw_circle(cx, cy, r * 1.36f, dark, 1.8f);
	al_draw_circle(cx, cy, r * 1.28f, al_map_rgb(232, 190, 110), 1.3f);
	al_draw_filled_circle(cx, cy, r * 1.12f, al_map_rgb(150, 106, 40));
	al_draw_circle(cx, cy, r * 1.12f, dark, 1.3f);
	for(int i = 0; i < 8; ++i) {
		const float a = ALLEGRO_PI * 2 * i / 8 + ALLEGRO_PI / 8, x = cx + std::cos(a) * r * 1.24f, y = cy + std::sin(a) * r * 1.24f;
		al_draw_filled_circle(x, y, r * 0.065f, al_map_rgb(226, 184, 104));
		al_draw_circle(x, y, r * 0.065f, dark, 0.9f);
		al_draw_line(x - r * 0.04f, y, x + r * 0.04f, y, dark, 0.8f);
	}
	mirror_glass(mirror_poly(cx, cy, 64, r, 0), cx, cy, r);
	al_draw_circle(cx, cy, r, dark, 1.5f);
}
// 威尼斯鏡：整個都是玻璃做的，外圈一片片玻璃花瓣、一圈雕花的玻璃邊，最上面一顆玻璃水滴
static void
draw_venetian_mirror_raw(float cx, float cy, float r) {
	const ALLEGRO_COLOR petal = al_map_rgb(204, 222, 232), edge = al_map_rgb(116, 146, 162), shine = al_map_rgb(244, 250, 252);
	al_draw_filled_circle(cx + 5, cy + 7, r * 1.45f, al_map_rgba(0, 0, 0, 50));
	al_draw_filled_circle(cx, cy - r * 1.66f, r * 0.16f, petal); // 頂上的玻璃水滴
	al_draw_circle(cx, cy - r * 1.66f, r * 0.16f, edge, 1.1f);
	al_draw_filled_triangle(cx - r * 0.12f, cy - r * 1.6f, cx + r * 0.12f, cy - r * 1.6f, cx, cy - r * 1.95f, petal);
	al_draw_line(cx - r * 0.12f, cy - r * 1.6f, cx, cy - r * 1.95f, edge, 1.1f);
	al_draw_line(cx + r * 0.12f, cy - r * 1.6f, cx, cy - r * 1.95f, edge, 1.1f);
	for(int i = 0; i < 16; ++i) {
		const float a = ALLEGRO_PI * 2 * i / 16 - ALLEGRO_PI / 2;
		const float big = i % 2 == 0, rr = r * (big ? 0.2f : 0.12f), d = r * (big ? 1.27f : 1.36f);
		const float x = cx + std::cos(a) * d, y = cy + std::sin(a) * d;
		al_draw_filled_circle(x, y, rr, petal);
		al_draw_circle(x, y, rr, edge, 1.1f);
		al_draw_filled_circle(x - rr * 0.3f, y - rr * 0.3f, rr * 0.3f, shine);
	}
	al_draw_filled_circle(cx, cy, r * 1.12f, al_map_rgb(186, 206, 218));
	al_draw_circle(cx, cy, r * 1.12f, edge, 1.3f);
	for(int i = 0; i < 24; ++i) { // 玻璃邊上的雕花（一圈小斜線）
		const float a = ALLEGRO_PI * 2 * i / 24;
		al_draw_line(cx + std::cos(a) * r * 1.02f, cy + std::sin(a) * r * 1.02f, cx + std::cos(a + 0.12f) * r * 1.1f,
			cy + std::sin(a + 0.12f) * r * 1.1f, shine, 1.2f);
	}
	mirror_glass(mirror_poly(cx, cy, 64, r, 0), cx, cy, r);
	al_draw_circle(cx, cy, r, edge, 1.3f);
}

// 依樣式名稱畫一面鏡子（中心 cx, cy，r 是鏡面半徑；拱形鏡的 r 是半寬、r2 是半高）
static void
draw_style_mirror(const char *style, float cx, float cy, float r, float r2 = 0) {
	const std::string st = style;
	const std::string key = st + std::to_string((int)r) + "x" + std::to_string((int)r2);
	if(st == "sunburst")
		draw_wall_mirror_cached(key, cx, cy, r * 2.05f + 8, r * 2.05f + 8, [r](float x, float y, float s) { draw_sunburst_mirror_raw(x, y, r * s); });
	else if(st == "octagon")
		draw_wall_mirror_cached(key, cx, cy, r * 1.36f + 8, r * 1.36f + 8, [r](float x, float y, float s) { draw_octagon_mirror_raw(x, y, r * s); });
	else if(st == "arch")
		draw_wall_mirror_cached(key, cx, cy, r * 1.4f + 8, r2 + r * 0.55f + 8, [r, r2](float x, float y, float s) { draw_arch_mirror_raw(x, y, r * s, r2 * s); });
	else if(st == "hexagon")
		draw_wall_mirror_cached(key, cx, cy, r * 1.3f + 8, r * 1.72f + 8, [r](float x, float y, float s) { draw_hexagon_mirror_raw(x, y, r * s); });
	else if(st == "porthole")
		draw_wall_mirror_cached(key, cx, cy, r * 1.4f + 8, r * 1.4f + 8, [r](float x, float y, float s) { draw_porthole_mirror_raw(x, y, r * s); });
	else if(st == "venetian")
		draw_wall_mirror_cached(key, cx, cy, r * 1.62f + 8, r * 2.0f + 8, [r](float x, float y, float s) { draw_venetian_mirror_raw(x, y, r * s); });
	else if(st == "oval")
		draw_oval_mirror(cx, cy, r, r2);
}

static void
draw_rect_mirror(float cx, float cy, float w2, float h2) {
	const float hw = w2 * 1.6f + 8, hh = h2 + w2 * 0.24f * 3.2f + 8;
	draw_wall_mirror_cached("rect" + std::to_string((int)w2) + "x" + std::to_string((int)h2), cx, cy, hw, hh,
		[w2, h2](float x, float y, float s) { draw_rect_mirror_raw(x, y, w2 * s, h2 * s); });
}
