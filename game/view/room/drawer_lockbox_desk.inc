// 第 3 面抽屜櫃（元素卡片、紅色抽屜裡的 7698 密碼箱）和抽屜櫃、數字箱、數字鍵盤、電腦桌的特寫。
// 這個檔案只給 view/RoomSetup.cpp include（拆檔：2026-12-19，使用者要求整理程式碼），不要單獨編譯或在別的地方 include：
// 裡面用到的東西（PS、make_hotspot、RoomProjection……）都定義在 RoomSetup.cpp 或排在它前面的 .inc 裡，順序不能換。

// ---------------------------------------------------------------------------
// 綠色抽屜裡的元素卡片（使用者 2026-12-16 要求）：白色卡片，上面 6 個紅色火焰、4 個藍色水滴、3 個綠色的風。
// 綠色抽屜打開後看得到，在抽屜櫃特寫裡點它撿進物品欄；物品欄裡再點一次可以看卡片特寫。
// ---------------------------------------------------------------------------
static PickupItem *element_card_item = nullptr; // 撿走了就不畫在抽屜裡

// 火、風、水的圖案：照使用者 2026-12-17 給的三張像素圖，11 x 11 格，'.' 是透明，數字是調色盤的第幾個顏色
static void
draw_pixel_icon(const char *const grid[11], const ALLEGRO_COLOR pal[4], float cx, float cy, float s) {
	const float cell = s / 11, x0 = cx - s / 2, y0 = cy - s / 2;
	for(int r = 0; r < 11; ++r)
		for(int c = 0; c < 11; ++c) {
			const char ch = grid[r][c];
			if(ch < '0' || ch > '3') continue;
			// 多畫 0.5 像素，縮小時格子之間不會露出縫
			al_draw_filled_rectangle(x0 + cell * c, y0 + cell * r, x0 + cell * (c + 1) + 0.5f, y0 + cell * (r + 1) + 0.5f, pal[ch - '0']);
		}
}

static void
draw_flame(float cx, float cy, float s) { // 中心 (cx, cy)、大小 s 的火焰
	static const char *const grid[11] = {
		".....0.....", "....01.....", "...011..0..", "..0112..10.", ".01122.0110", ".0122123110",
		"01123332210", "01123322100", ".011222100.", "..0111100..", "...00000...",
	};
	const ALLEGRO_COLOR pal[4] = {al_map_rgb(0x90, 0x40, 0x39), al_map_rgb(0xD9, 0x6C, 0x4D), al_map_rgb(0xF1, 0xA9, 0x61), al_map_rgb(0xF9, 0xDA, 0x88)};
	draw_pixel_icon(grid, pal, cx, cy, s);
}

static void
draw_water_drop(float cx, float cy, float s) { // 水滴
	static const char *const grid[11] = {
		".....0.....", "....010....", "....010....", "...01210...", "..0123110..", ".012332110.",
		".012322110.", ".012222110.", ".001111100.", "..0011100..", "....000....",
	};
	const ALLEGRO_COLOR pal[4] = {al_map_rgb(0x31, 0x57, 0x7B), al_map_rgb(0x4D, 0x99, 0xCA), al_map_rgb(0x83, 0xD5, 0xED), al_map_rgb(0xD0, 0xF4, 0xF2)};
	draw_pixel_icon(grid, pal, cx, cy, s);
}

static void
draw_wind(float cx, float cy, float s) { // 風（綠色的漩渦）
	static const char *const grid[11] = {
		".....000...", "...011210..", "..01000210.", ".010...0210", ".01..000210", "00100122310",
		"01233211000", ".011210.010", "..0000.010.", "...012210..", "....0000...",
	};
	const ALLEGRO_COLOR pal[4] = {al_map_rgb(0x45, 0x74, 0x6E), al_map_rgb(0x69, 0xB3, 0x92), al_map_rgb(0xA0, 0xE2, 0xB4), al_map_rgb(0xD1, 0xF3, 0xD2)};
	draw_pixel_icon(grid, pal, cx, cy, s);
}

// 在 r 裡畫整張卡片（抽屜裡、物品欄圖示、特寫共用）：6 火、4 水、3 風打散排列（使用者要求亂序）。
// 5 欄 x 3 列共 15 格，F 火、W 水、A 風、. 空格；每格再稍微錯開一點，看起來不像排好的
static void
draw_element_card(const Rectangle &r) {
	const float w = r.x2 - r.x1, h = r.y2 - r.y1;
	al_draw_filled_rounded_rectangle(r.x1, r.y1, r.x2, r.y2, w * 0.05f, w * 0.05f, al_map_rgb(250, 248, 238));
	al_draw_rounded_rectangle(r.x1, r.y1, r.x2, r.y2, w * 0.05f, w * 0.05f, al_map_rgb(120, 110, 90), std::max(1.0f, w * 0.012f));
	static const char layout[] = "FWAF.WFAWF.AFWF";
	static const float jx[15] = {0.10f, -0.15f, 0.20f, -0.05f, 0, 0.18f, -0.20f, 0.05f, 0.15f, -0.08f, 0, -0.18f, 0.12f, -0.08f, -0.05f};
	static const float jy[15] = {-0.15f, 0.12f, -0.05f, 0.18f, 0, -0.10f, 0.15f, -0.18f, 0.05f, 0.12f, 0, 0.08f, -0.12f, 0.15f, -0.08f};
	const float cw = w / 5, ch = h / 3, s = std::min(cw * 0.7f, ch * 0.62f); // 每格大小、圖案大小
	for(int i = 0; i < 15; ++i) {
		const float cx = r.x1 + cw * (i % 5 + 0.5f + jx[i]), cy = r.y1 + ch * (i / 5 + 0.5f + jy[i]);
		if(layout[i] == 'F') draw_flame(cx, cy, s);
		else if(layout[i] == 'W') draw_water_drop(cx, cy, s);
		else if(layout[i] == 'A') draw_wind(cx, cy, s);
	}
}

// 卡片在綠色抽屜（第 2 個）裡的位置：放在抽屜裡靠下面
static Rectangle
drawer_battery_area(const Rectangle &cabinet) {
	// 藍色抽屜（第 1 層）底板中間，橫躺
	float dy1, dy2;
	drawer_span(cabinet, 1, dy1, dy2);
	const float fx1 = cabinet.x1 + 6, fx2 = cabinet.x2 - 6, cx = (fx1 + fx2) / 2;
	const float w = (fx2 - fx1) * 0.3f, h = w * 0.3f;
	return Rectangle(cx - w / 2, dy2 - 5 - h, cx + w / 2, dy2 - 5);
}

static Rectangle
element_card_area(const Rectangle &cabinet) {
	float dy1, dy2;
	drawer_span(cabinet, 2, dy1, dy2);
	const float fx1 = cabinet.x1 + 6, fx2 = cabinet.x2 - 6, cx = (fx1 + fx2) / 2;
	const float h = (dy2 - dy1) * 0.5f, w = h * 1.6f;
	return Rectangle(cx - w / 2, dy2 - 6 - h, cx + w / 2, dy2 - 6);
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
		if(PS.drawer_open[k]) {
			// 打開的門（照使用者 2026-12-16 的開法草圖）：鉸鏈在右邊，門片往右、往玩家這邊轉開。
			// 原本的位置變成櫃子裡面（空的）：深色的洞、後面的木板和底板
			al_draw_filled_rectangle(fx1, fy1, fx2, fy2, al_map_rgb(30, 22, 15));
			const float bi = 12;                                                                       // 裡面往後縮的距離
			al_draw_filled_rectangle(fx1 + bi, fy1 + bi * 0.6f, fx2 - bi, fy2 - bi, al_map_rgb(120, 82, 50)); // 後面的木板
			draw_quad({fx1 + bi, fy2 - bi, fx2 - bi, fy2 - bi, fx2, fy2, fx1, fy2}, al_map_rgb(165, 115, 72), al_map_rgb(60, 40, 22), 1); // 底板
			draw_quad({fx1, fy1, fx1 + bi, fy1 + bi * 0.6f, fx1 + bi, fy2 - bi, fx1, fy2}, al_map_rgb(95, 62, 36), al_map_rgb(60, 40, 22), 1); // 左側板
			if(k == 0) draw_lock_box(a); // 紅色抽屜裡放著密碼箱
			if(k == 2 && element_card_item && !element_card_item->taken()) draw_element_card(element_card_area(a)); // 綠色抽屜裡放著卡片
			if(k == 1 && !PS.drawer_battery_taken) draw_drawer_battery(drawer_battery_area(a));                    // 藍色抽屜裡躺著一顆電池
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

// ---------------------------------------------------------------------------
// 第 3 面紅色抽屜裡的密碼箱（使用者 2026-12-16 草圖）：灰色金屬箱，四欄 A B C D，
// 每欄由上到下是字母、上箭頭、數字、下箭頭，按箭頭數字 +1 / -1（0 ~ 9 循環）。
// 密碼 7698（A B C D 對應第一關魔方陣的字母：A=7、B=6、C=9、D=8，使用者 2026-12-16 確認），轉對就打開；
// 裡面先不放東西（使用者要求）。
// ---------------------------------------------------------------------------
static const int lock_code[4] = {7, 6, 9, 8};
static void draw_hand_mirror(float cx, float cy, float w);
// 密碼箱裡鏡子的範圍（畫和點共用）：直立靠在後面的板子前
static Rectangle
lock_mirror_area(const Rectangle &b) {
	const float bi = std::min<float>(8, (b.y2 - b.y1) * 0.18f);
	const float ih = (b.y2 - b.y1) - bi * 1.6f, iw = (b.x2 - b.x1) - bi * 2;
	const float w = std::min(iw * 0.7f, ih * 0.8f / 0.48f), h = w * 0.48f;
	const float cx = (b.x1 + b.x2) / 2, bottom = b.y2 - bi * 0.5f;
	return Rectangle(cx - w / 2, bottom - h, cx + w / 2, bottom);
}

// 密碼箱正面在紅色抽屜（第 0 個）裡的位置：放在抽屜的底板上，左右留一點空
static Rectangle
lock_box_area(const Rectangle &cabinet) {
	float dy1, dy2;
	drawer_span(cabinet, 0, dy1, dy2);
	const float fx1 = cabinet.x1 + 6, fx2 = cabinet.x2 - 6;
	return Rectangle(fx1 + 16, dy1 + 9, fx2 - 16, dy2 - 3);
}

// 第 col 欄的各部分：字母、上箭頭、數字窗、下箭頭（由上到下平分成 4 列）
static void
lock_column(const Rectangle &box, int col, Rectangle &letter, Rectangle &up, Rectangle &digit, Rectangle &down) {
	const double pad = 4, cw = (box.x2 - box.x1 - pad * 2) / 4, rh = (box.y2 - box.y1 - pad * 2) / 4;
	const double x1 = box.x1 + pad + cw * col, x2 = x1 + cw, y = box.y1 + pad;
	letter = Rectangle(x1, y, x2, y + rh);
	up = Rectangle(x1, y + rh, x2, y + rh * 2);
	digit = Rectangle(x1, y + rh * 2, x2, y + rh * 3);
	down = Rectangle(x1, y + rh * 3, x2, y + rh * 4);
}

// 用小字型縮放到高度 h，畫在 (x, y) 正中間（房間裡很小、特寫裡會跟著放大）
static void
draw_scaled_text(float x, float y, float h, ALLEGRO_COLOR color, const char *text) {
	ALLEGRO_FONT *font = FontCenter::get_instance()->caviar_dreams[FontSize::MEDIUM];
	const float lh = al_get_font_line_height(font), k = h / lh;
	ALLEGRO_TRANSFORM T, old;
	al_copy_transform(&old, al_get_current_transform());
	al_identity_transform(&T);
	al_scale_transform(&T, k, k);
	al_translate_transform(&T, x, y);
	al_compose_transform(&T, &old);
	al_use_transform(&T);
	al_draw_text(font, color, 0, -lh / 2, ALLEGRO_ALIGN_CENTRE, text);
	al_use_transform(&old);
}

static void
draw_key_card(const Rectangle &r, bool back) {
	const float w = r.x2 - r.x1, h = r.y2 - r.y1, rad = std::min(w, h) * 0.08f;
	al_draw_filled_rounded_rectangle(r.x1, r.y1, r.x2, r.y2, rad, rad, al_map_rgb(200, 200, 205)); // 和第一關魔方陣同色的灰（使用者 2026-12-17）
	if(back) {
		al_draw_filled_rectangle(r.x1, r.y1 + h * 0.12f, r.x2, r.y1 + h * 0.3f, al_map_rgb(30, 30, 32)); // 磁條
		draw_scaled_text(r.x1 + w * 0.5f, r.y1 + h * 0.64f, h * 0.42f, al_map_rgb(25, 25, 25), "15"); // 黑字
	} else {
		const float ty = r.y1 + h * 0.5f, th = h * 0.5f;
		draw_scaled_text(r.x1 + w * 0.17f, ty, th, al_map_rgb(225, 70, 60), "N");
		draw_scaled_text(r.x1 + w * 0.34f, ty, th, al_map_rgb(95, 165, 245), "o");
		draw_scaled_text(r.x1 + w * 0.46f, ty, th, al_map_rgb(45, 115, 40), ".");
		// 一團黑色：幾個圓疊成不規則的形狀
		const float bx = r.x1 + w * 0.72f, by = r.y1 + h * 0.5f, br = h * 0.17f;
		const float off[6][3] = {{0, 0, 1.0f}, {-0.8f, -0.4f, 0.75f}, {0.7f, -0.5f, 0.8f}, {0.9f, 0.45f, 0.7f}, {-0.6f, 0.6f, 0.75f}, {0.1f, 0.85f, 0.6f}};
		for(const auto &o : off) al_draw_filled_circle(bx + o[0] * br, by + o[1] * br, o[2] * br, al_map_rgb(20, 20, 20));
	}
	al_draw_rounded_rectangle(r.x1, r.y1, r.x2, r.y2, rad, rad, al_map_rgb(40, 40, 40), std::max(1.0f, h * 0.025f));
}

static void
draw_lock_box(const Rectangle &cabinet) {
	const Rectangle b = lock_box_area(cabinet);
	const float x1 = b.x1, y1 = b.y1, x2 = b.x2, y2 = b.y2;
	const ALLEGRO_COLOR edge = al_map_rgb(70, 72, 76);
	// 頂面（看得到一點）：灰色金屬
	draw_quad({x1 + 4, y1 - 5, x2 - 4, y1 - 5, x2, y1, x1, y1}, al_map_rgb(205, 207, 212), edge, 1);
	if(PS.lock_open) {
		// 打開了（使用者 2026-12-16 要求從側面開）：正面那片像門一樣，鉸鏈在右邊、往右往玩家這邊轉開；
		// 原本正面的位置看得到箱子裡面（空的）：深色的洞、後面的板子、底板、左側板
		const float bi = std::min<float>(8, (y2 - y1) * 0.18f);
		al_draw_filled_rectangle(x1, y1, x2, y2, al_map_rgb(30, 31, 34));
		al_draw_filled_rectangle(x1 + bi, y1 + bi * 0.6f, x2 - bi, y2 - bi, al_map_rgb(95, 97, 102));                // 後面的板子
		draw_quad({x1 + bi, y2 - bi, x2 - bi, y2 - bi, x2, y2, x1, y2}, al_map_rgb(130, 132, 138), edge, 1);          // 底板
		draw_quad({x1, y1, x1 + bi, y1 + bi * 0.6f, x1 + bi, y2 - bi, x1, y2}, al_map_rgb(75, 77, 82), edge, 1);       // 左側板
		al_draw_rectangle(x1, y1, x2, y2, edge, 1.5f);
		if(!PS.lock_mirror_taken) {
			const Rectangle mr = lock_mirror_area(b);
			draw_hand_mirror((mr.x1 + mr.x2) / 2, (mr.y1 + mr.y2) / 2, mr.x2 - mr.x1);
		}
		// 門片：右邊（鉸鏈）不動，左邊轉到右邊、靠近玩家所以看起來比較高、變窄
		const float open_w = (x2 - x1) * 0.28f, grow = 4;
		const float ex = x2 + open_w;
		draw_quad({x2, y1, ex, y1 - grow, ex, y2 + grow, x2, y2}, al_map_rgb(170, 173, 178), edge, 1.5f);
		draw_quad({ex, y1 - grow, ex + 2.5f, y1 - grow + 1, ex + 2.5f, y2 + grow - 1, ex, y2 + grow}, al_map_rgb(110, 112, 118), edge, 0); // 門的厚度
		return;
	}
	// 正面：灰色金屬，上面亮、下面暗，上緣一條反光
	const int bands = 6;
	for(int i = 0; i < bands; ++i) {
		const float t = static_cast<float>(i) / bands;
		const unsigned char c = static_cast<unsigned char>(185 - 45 * t);
		al_draw_filled_rectangle(x1, y1 + (y2 - y1) * t, x2, y1 + (y2 - y1) * (t + 1.0f / bands), al_map_rgb(c, c + 2, c + 6));
	}
	al_draw_line(x1 + 2, y1 + 1.5f, x2 - 2, y1 + 1.5f, al_map_rgb(235, 237, 240), 1);
	al_draw_rectangle(x1, y1, x2, y2, edge, 1.5f);
	// 四個角的螺絲
	const float r = 1.6f;
	for(float sx : {x1 + 3, x2 - 3})
		for(float sy : {y1 + 3, y2 - 3}) al_draw_filled_circle(sx, sy, r, al_map_rgb(110, 112, 118));
	const char *letters[4] = {"A", "B", "C", "D"};
	const ALLEGRO_COLOR ink = al_map_rgb(30, 30, 34);
	for(int col = 0; col < 4; ++col) {
		Rectangle L, U, D, W;
		lock_column(b, col, L, U, W, D);
		const float cx = (L.x1 + L.x2) / 2, rh = L.y2 - L.y1;
		draw_scaled_text(cx, (L.y1 + L.y2) / 2, rh * 0.9f, ink, letters[col]);
		// 上箭頭、下箭頭：深灰色三角形
		const float aw = std::min<float>((L.x2 - L.x1) * 0.28f, rh * 0.4f), ah = rh * 0.32f;
		const float uy = (U.y1 + U.y2) / 2, dy = (D.y1 + D.y2) / 2;
		al_draw_filled_triangle(cx, uy - ah, cx - aw, uy + ah, cx + aw, uy + ah, al_map_rgb(55, 57, 62));
		al_draw_filled_triangle(cx, dy + ah, cx - aw, dy - ah, cx + aw, dy - ah, al_map_rgb(55, 57, 62));
		// 數字：直接寫在金屬面上（使用者要求不要白色框）
		const char digit[2] = {static_cast<char>('0' + PS.lock_digits[col]), 0};
		draw_scaled_text(cx, (W.y1 + W.y2) / 2, rh * 0.85f, ink, digit);
	}
}

// 點 p（場景座標）落在哪一欄的上 / 下箭頭：改數字並回傳 true；轉到 7698 時箱子打開（打開後就不能再轉）
static bool
click_lock_box(ViewManager &VM, const Rectangle &cabinet, const Point &p) {
	if(PS.lock_open) return false;
	const Rectangle b = lock_box_area(cabinet);
	for(int col = 0; col < 4; ++col) {
		Rectangle L, U, D, W;
		lock_column(b, col, L, U, W, D);
		if(p.overlap(U)) PS.lock_digits[col] = (PS.lock_digits[col] + 1) % 10;
		else if(p.overlap(D)) PS.lock_digits[col] = (PS.lock_digits[col] + 9) % 10;
		else continue;
		if(std::equal(PS.lock_digits, PS.lock_digits + 4, lock_code)) {
			PS.lock_open = true;
		}
		return true;
	}
	return false;
}

// 拿著 item 點第 k 個抽屜：顏色對了就打開抽屜，USB 插在抽屜上（從物品欄拿掉），回傳 true；不對回傳 false
static bool
try_open_drawer(ViewManager &VM, int k, const std::string &item) {
	if(k < 0 || PS.drawer_open[k] || item != drawer_usb[k]) return false;
	PS.drawer_open[k] = true;
	VM.inventory.remove(item);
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
	// 點框外面關掉；紅色抽屜開著時，點密碼箱的上 / 下箭頭可以轉數字
	bool on_click(const Point &m) override {
		if(!m.overlap(panel())) return true;
		const Point q = vm.hotspot_group_to_scene("R1_S", "drawers", panel(), m);
		if(PS.drawer_open[2] && element_card_item && !element_card_item->taken() && q.overlap(element_card_area(cabinet))) {
			element_card_item->pick_up(vm);  // 撿起綠色抽屜裡的卡片，順便打開卡片特寫
			vm.open_popup(ItemId::element_card);
			return false;
		}
		if(PS.drawer_open[1] && !PS.drawer_battery_taken && q.overlap(drawer_battery_area(cabinet))) {
			PS.drawer_battery_taken = true; // 撿起藍色抽屜裡的電池
			vm.inventory.add(ItemId::battery4);
			return false;
		}
		if(PS.drawer_open[0] && PS.lock_open && !PS.lock_mirror_taken && q.overlap(lock_mirror_area(lock_box_area(cabinet)))) {
			PS.lock_mirror_taken = true; // 撿起密碼箱裡的鏡子
			vm.inventory.add(ItemId::hand_mirror);
			return false;
		}
		if(PS.drawer_open[0]) click_lock_box(vm, cabinet, q);
		return false;
	}
	// 拿著 USB 點對應顏色的抽屜：打開抽屜
	bool on_use(const Point &m, const std::string &item_id) override {
		const int k = drawer_at(cabinet, vm.hotspot_group_to_scene("R1_S", "drawers", panel(), m));
		return try_open_drawer(vm, k, item_id);
	}
private:
	ViewManager &vm;
	Rectangle cabinet;
};

// 電腦桌特寫時螢幕亮起來，顯示火、風、水三個圖案（使用者 2026-12-16 要求）；screen 是螢幕黑色那塊在房間畫面上的範圍
// 電腦打開後螢幕上的雷射圖（照使用者 2026-12-16 的草圖）：一個框，中間一條直線分成左右兩格，
// 依照現在開著的雷射畫線：藍色（第一顆魔方）在右格上緣和右緣，綠色（第二顆魔方）在左格是 ┌┐，紅色沿著底邊橫過兩格
static void
draw_laser_map(const Rectangle &screen, bool blue, bool blue2, bool blue3, bool green, bool green2, bool red, bool red2) {
	const float w = screen.x2 - screen.x1, h = screen.y2 - screen.y1;
	al_draw_filled_rectangle(screen.x1, screen.y1, screen.x2, screen.y2, al_map_rgb(248, 247, 236));
	const float mx = w * 0.06f, my = h * 0.1f;               // 框和螢幕邊緣的距離
	const float x1 = screen.x1 + mx, y1 = screen.y1 + my, x2 = screen.x2 - mx, y2 = screen.y2 - my;
	const float bw = x2 - x1, bh = y2 - y1, t = std::max(1.0f, h * 0.035f);
	auto P = [&](float fx, float fy) { return std::make_pair(x1 + bw * fx, y1 + bh * fy); };
	auto line = [&](std::initializer_list<std::pair<float, float>> pts, ALLEGRO_COLOR c) {
		const std::pair<float, float> *prev = nullptr;
		for(const auto &q : pts) {
			if(prev) {
				auto a = P(prev->first, prev->second), b = P(q.first, q.second);
				al_draw_line(a.first, a.second, b.first, b.second, c, t);
			}
			prev = &q;
		}
	};
	al_draw_rectangle(x1, y1, x2, y2, al_map_rgb(25, 25, 25), t * 1.2f);
	line({{0.535f, 0}, {0.535f, 1}}, al_map_rgb(25, 25, 25));
	if(blue) line({{0.57f, 0.09f}, {0.935f, 0.09f}, {0.935f, 0.84f}}, al_map_rgb(100, 170, 245));
	// 藍色 pattern 2（使用者 2026-12-17 給的圖）：從中間那條線往右、高度在中間，走到右邊再往下到底
	if(blue2) line({{0.585f, 0.53f}, {0.965f, 0.53f}, {0.965f, 1.0f}}, al_map_rgb(100, 170, 245)); // 照使用者 2026-12-17 的圖量的
	// 藍色 pattern 3（5 那格的門打開擋住光）：只有右邊一條直線，從中間的高度往下到底（使用者 2026-12-17 的圖 IMG_0207）
	if(blue3) line({{0.965f, 0.53f}, {0.965f, 1.0f}}, al_map_rgb(100, 170, 245));
	if(green) line({{0.06f, 0.9f}, {0.06f, 0.09f}, {0.47f, 0.09f}, {0.47f, 0.84f}}, al_map_rgb(45, 110, 40));
	// 綠色 pattern 2（使用者 2026-12-17 給的圖）：從左下往上到中間的高度，再往右越過中間那條線一點
	if(green2) line({{0.06f, 1.0f}, {0.06f, 0.54f}, {0.599f, 0.54f}}, al_map_rgb(45, 110, 40));
	if(red) line({{0.06f, 0.9f}, {0.95f, 0.9f}}, al_map_rgb(225, 85, 75));
	// 紅色 pattern 2（使用者 2026-12-17 給的圖）：沿底邊走過中間那條線一點，轉往上到中間的高度
	if(red2) line({{0.06f, 0.9f}, {0.599f, 0.9f}, {0.599f, 0.5f}}, al_map_rgb(225, 85, 75));
}

static void
draw_desk_screen_on(const Rectangle &screen) {
	// 電腦桌面（使用者 2026-12-17 要求）：黑色背景，上方由左到右一排小的火、風、水圖案（提示密碼），下面是法師人物圖
	al_draw_filled_rectangle(screen.x1, screen.y1, screen.x2, screen.y2, al_map_rgb(0, 0, 0));
	const float w = screen.x2 - screen.x1, h = screen.y2 - screen.y1;
	// 三個圖案排成一個往上拱的圓弧（使用者 2026-12-17 要求縮小、排成弧形）：中間的風最高，左右的火、水低一點
	const float icon = h * 0.14f, iy = screen.y1 + h * 0.05f + icon * 1.0f; // iy：左右兩個的高度
	for(int i = 0; i < 3; ++i) {
		const float cx = (screen.x1 + screen.x2) / 2 + (i - 1) * icon * 1.7f;
		const float cy = iy - (i == 1 ? icon * 0.55f : 0);
		if(i == 0) draw_flame(cx, cy, icon);
		else if(i == 1) draw_wind(cx, cy, icon);
		else draw_water_drop(cx, cy, icon);
	}
	ALLEGRO_BITMAP *img = ImageCenter::get_instance()->get("./assets/image/computer_wizard.png");
	if(img) {
		const float iw = al_get_bitmap_width(img), ih = al_get_bitmap_height(img);
		const float top = iy + icon / 2 + h * 0.04f, avail_h = screen.y2 - h * 0.04f - top;
		const float dh = std::min(avail_h, w * 0.9f * ih / iw), dw = dh * iw / ih;
		al_draw_scaled_bitmap(img, 0, 0, iw, ih, (screen.x1 + screen.x2 - dw) / 2, top, dw, dh, 0);
	}
}

// 第 5 面箱子的特寫：放大畫箱子，點七段數字的每一段亮暗切換，三個數字排成 783 箱子就打開（使用者 2026-12-16 要求；2026-12-20 答案從 873 改成 783）
class DigitBoxCloseup : public Closeup
{
public:
	DigitBoxCloseup(ViewManager &vm, const Rectangle &room_box) : vm(vm), room_box(room_box) {}
	bool on_click(const Point &m) override {
		if(!m.overlap(panel())) return true;
		const Rectangle b = big_box();
		const float k = scale();
		if(PS.box_open) {
			// 點箱子裡的灰色 USB：撿進物品欄
			const Rectangle ur = box_usb_rect(b, k);
			if(!PS.box_usb_taken && box_usb_item && m.x >= ur.x1 && m.x <= ur.x2 && m.y >= ur.y1 && m.y <= ur.y2) {
				box_usb_item->pick_up(vm);
				return false;
			}
			// 點內門的把手：內門打開，露出後面的鏡子
			const Rectangle hr = box_handle_rect(b, k);
			if(!PS.box_inner_open && m.x >= hr.x1 - 6 && m.x <= hr.x2 + 6 && m.y >= hr.y1 - 6 && m.y <= hr.y2 + 6) {
				PS.box_inner_open = true;
				update_green_pattern(vm); // 綠色已經是 green_2 的話，第 3 面雷射箱的綠燈亮
				check_laser_box(vm);
			}
			return false;
		}
		for(int i = 0; i < 3; ++i)
			for(int sg = 0; sg < 7; ++sg) {
				float x1, y1, x2, y2, t;
				seven_segment_line(box_digit_rect(b, k, i), sg, x1, y1, x2, y2, t);
				const float pad = t * 0.7f;
				if(m.x < std::min(x1, x2) - pad || m.x > std::max(x1, x2) + pad || m.y < std::min(y1, y2) - pad || m.y > std::max(y1, y2) + pad) continue;
				PS.box_segs[i] ^= 1 << sg;
				// 8 = 七段全亮、7 = 上 + 左上 + 右上 + 右下（左上一定要亮，使用者要求）、3 = 上 + 右上 + 右下 + 下 + 中間
				if(PS.box_segs[0] == 0x27 && PS.box_segs[1] == 0x7F && PS.box_segs[2] == 0x4F) {
					PS.box_open = true;
				}
				return false;
			}
		return false;
	}
protected:
	void draw_content() override {
		// 只畫在框裡面：打開後往上翻的門超出框的部分裁掉
		const Rectangle &p = panel();
		int ox, oy, ow, oh;
		al_get_clipping_rectangle(&ox, &oy, &ow, &oh);
		const int inset = 6; // 不要蓋到框的黑邊
		al_set_clipping_rectangle((int)p.x1 + inset, (int)p.y1 + inset, (int)(p.x2 - p.x1) - 2 * inset, (int)(p.y2 - p.y1) - 2 * inset);
		draw_box_scaled(big_box(), scale(), true);
		// 綠色雷射被第 7 面三角鏡反射（green_2）、內門也開了：特寫裡也畫出從玩家這邊射進玻璃後面那個孔的光束
		// （和房間裡一樣上窄下寬、外面深中間淺；使用者 2026-12-17 指出特寫裡沒有光）
		if(PS.box_open && PS.box_inner_open && vm.laser_on("green_2")) {
			const Rectangle b = big_box();
			const float k = scale(), hx = (b.x1 + b.x2) / 2, hy = (b.y1 + b.y2) / 2;
			const float hr = ((b.x2 - b.x1) - 26 * k) * 0.13f; // 孔的半徑（同 draw_box_scaled）
			const float top = hr * 0.8f, bot = hr * 1.7f, by = p.y2;
			const ALLEGRO_COLOR col[2] = {al_map_rgb(40, 220, 80), al_map_rgb(195, 245, 205)};
			for(int pass = 0; pass < 2; ++pass) {
				const float m = pass == 0 ? 1.0f : 0.35f, h1 = top * m, h2 = bot * m;
				al_draw_filled_triangle(hx - h1, hy, hx + h1, hy, hx + h2, by, col[pass]);
				al_draw_filled_triangle(hx - h1, hy, hx + h2, by, hx - h2, by, col[pass]);
				al_draw_filled_circle(hx, hy, h1, col[pass]);
			}
		}
		al_set_clipping_rectangle(ox, oy, ow, oh);
	}
private:
	float scale() const {
		const Rectangle &p = panel();
		// 放大到幾乎塞滿框（使用者 2026-12-17 要求放大）；打開後一樣大，往上翻的門超出框就裁掉（使用者說不用放進畫面）
		const double hh = (room_box.y2 - room_box.y1) * 1.1;
		return std::min((p.x2 - p.x1) * 0.8 / (room_box.x2 - room_box.x1), (p.y2 - p.y1) * 0.88 / hh);
	}
	Rectangle big_box() const {
		const Rectangle &p = panel();
		const float k = scale(), w = (room_box.x2 - room_box.x1) * k, h = (room_box.y2 - room_box.y1) * k;
		const float cx = (p.x1 + p.x2) / 2, cy = (p.y1 + p.y2) / 2 + 5 * k / 2;
		return Rectangle(cx - w / 2, cy - h / 2, cx + w / 2, cy + h / 2);
	}
	ViewManager &vm;
	Rectangle room_box;
};

// 數字鍵盤的特寫（使用者 2026-12-16 要求「數字鍵盤特寫要能按每一個按鈕」）：從電腦桌特寫點鍵盤打開。
// 從正上方看的黑色數字鍵盤，4 欄 x 5 列（和桌上那個一樣）：
//   Num / * -、7 8 9 +、4 5 6 Back、1 2 3 Enter（佔兩列）、0 000 .
// 每個鍵都能按：按下去會變亮一下，按的內容顯示在鍵盤上方（Back 刪一個字，Num 開關綠色指示燈）；
// Enter：輸入 634 電腦打開（螢幕改成雷射圖），密碼錯就清掉重打。點框外面回到電腦桌的特寫。
class KeypadCloseup : public Closeup
{
public:
	explicit KeypadCloseup(ViewManager &vm) : vm(vm) {}
	std::string input; // 目前按出來的字（之後做謎題可以讀這個）
	bool on_click(const Point &m) override {
		if(!m.overlap(panel())) { vm.open_popup("desk"); return false; }
		for(int i = 0; i < key_count; ++i) {
			if(!m.overlap(key_rects[i])) continue;
			const std::string k = keys[i].label;
			pressed = i;
			pressed_time = al_get_time();
			if(k == "Num") num_lock = !num_lock;
			else if(k == "Back") { if(!input.empty()) input.pop_back(); }
			else if(k == "Enter") {
				// 密碼 634（螢幕上火、風、水的順序，卡片上火 6 個、風 3 個、水 4 個）：電腦打開，回到電腦桌特寫看螢幕
				if(input == "634" && !vm.flag(GameFlag::computer_on)) {
					vm.set_flag(GameFlag::computer_on);
					vm.open_popup("desk");
				} else if(!vm.flag(GameFlag::computer_on)) vm.show_message("Wrong code.");
				input.clear();
			}
			else if(input.size() + k.size() <= 12) input += k;
			break;
		}
		return false;
	}
protected:
	void draw_content() override {
		const Rectangle &p = panel();
		const double pw = p.x2 - p.x1, ph = p.y2 - p.y1, cx = (p.x1 + p.x2) / 2;
		ALLEGRO_FONT *font = FontCenter::get_instance()->caviar_dreams[FontSize::MEDIUM];
		ALLEGRO_FONT *small = FontCenter::get_instance()->caviar_dreams[FontSize::SMALL];
		// 上方：按出來的內容
		const double disp_h = ph * 0.12, top = p.y1 + ph * 0.06;
		const double body_h = ph * 0.74, body_w = body_h * 0.62;
		const double bx1 = cx - body_w / 2, by1 = top + disp_h + ph * 0.04, bx2 = cx + body_w / 2, by2 = by1 + body_h;
		al_draw_filled_rounded_rectangle(bx1, top, bx2, top + disp_h, 6, 6, al_map_rgb(225, 235, 225));
		al_draw_rounded_rectangle(bx1, top, bx2, top + disp_h, 6, 6, al_map_rgb(90, 90, 95), 2);
		al_draw_text(font, al_map_rgb(30, 30, 30), bx2 - 10, top + (disp_h - al_get_font_line_height(font)) / 2, ALLEGRO_ALIGN_RIGHT, input.c_str());
		// 機身：黑色圓角，上方一條空白放綠色指示燈
		al_draw_filled_rounded_rectangle(bx1, by1, bx2, by2, 14, 14, al_map_rgb(20, 20, 22));
		al_draw_rounded_rectangle(bx1, by1, bx2, by2, 14, 14, al_map_rgb(70, 70, 75), 3);
		const double band = body_h * 0.12;
		al_draw_filled_circle(bx1 + body_w * 0.82, by1 + band * 0.5, 5, num_lock ? al_map_rgb(60, 220, 80) : al_map_rgb(40, 70, 45));
		// 按鍵
		const double gx1 = bx1 + body_w * 0.05, gx2 = bx2 - body_w * 0.05, gy1 = by1 + band, gy2 = by2 - body_h * 0.04;
		const double cw = (gx2 - gx1) / 4, ch = (gy2 - gy1) / 5, gap = cw * 0.08;
		const bool flash = pressed >= 0 && al_get_time() - pressed_time < 0.15;
		for(int i = 0; i < key_count; ++i) {
			const Key &k = keys[i];
			const Rectangle r(gx1 + cw * k.c + gap, gy1 + ch * k.r + gap, gx1 + cw * (k.c + k.w) - gap, gy1 + ch * (k.r + k.h) - gap);
			key_rects[i] = r;
			const bool down = flash && pressed == i;
			al_draw_filled_rounded_rectangle(r.x1, r.y1, r.x2, r.y2, 5, 5, down ? al_map_rgb(110, 110, 118) : al_map_rgb(48, 48, 52));
			al_draw_rounded_rectangle(r.x1, r.y1, r.x2, r.y2, 5, 5, al_map_rgb(85, 85, 90), 1.5);
			// 字太長（Num、Back、Enter、000）用小一號的字，才放得進鍵帽
			ALLEGRO_FONT *kf = std::string(k.label).size() > 2 ? small : font;
			al_draw_text(kf, al_map_rgb(235, 235, 235), (r.x1 + r.x2) / 2, (r.y1 + r.y2 - al_get_font_line_height(kf)) / 2,
				ALLEGRO_ALIGN_CENTRE, k.label);
		}
		(void)pw;
	}
private:
	struct Key { const char *label; int c, r, w, h; };
	static constexpr int key_count = 19;
	static constexpr Key keys[key_count] = {
		{"Num", 0, 0, 1, 1}, {"/", 1, 0, 1, 1}, {"*", 2, 0, 1, 1}, {"-", 3, 0, 1, 1},
		{"7", 0, 1, 1, 1}, {"8", 1, 1, 1, 1}, {"9", 2, 1, 1, 1}, {"+", 3, 1, 1, 1},
		{"4", 0, 2, 1, 1}, {"5", 1, 2, 1, 1}, {"6", 2, 2, 1, 1}, {"Back", 3, 2, 1, 1},
		{"1", 0, 3, 1, 1}, {"2", 1, 3, 1, 1}, {"3", 2, 3, 1, 1}, {"Enter", 3, 3, 1, 2},
		{"0", 0, 4, 1, 1}, {"000", 1, 4, 1, 1}, {".", 2, 4, 1, 1},
	};
	ViewManager &vm;
	Rectangle key_rects[key_count];
	int pressed = -1;
	double pressed_time = 0;
	bool num_lock = true;
};

// 第 8 面電腦桌的特寫（使用者 2026-12-16 要求）：只放大桌面那一塊（螢幕、桌面上的東西），桌面以下（桌腳、底座）不畫；
// 綠色 USB 還在桌上的話，特寫裡點它一樣可以撿起來。點框外面關掉
class DeskCloseup : public Closeup
{
public:
	// focus：房間畫面上要放大的範圍（螢幕上緣到桌面前緣），draw_desk：畫整張電腦桌（房間座標）
	DeskCloseup(ViewManager &vm, const Rectangle &focus, std::function<void()> draw_desk, PickupItem *usb, const Rectangle &usb_area,
		const Rectangle &keypad_area, const Rectangle &screen, const Rectangle &mouse_area)
		: vm(vm), focus(focus), draw_desk(draw_desk), usb(usb), usb_area(usb_area), keypad_area(keypad_area), screen(screen), mouse_area(mouse_area) {}
	bool on_click(const Point &m) override {
		if(!m.overlap(panel())) return true;
		const Point q = to_scene(m);
		if(usb && !usb->taken() && q.overlap(usb_area)) usb->pick_up(vm);
		else if(PS.keypad_plugged && q.overlap(keypad_area)) vm.open_popup("keypad"); // 點數字鍵盤：打開鍵盤特寫
		else if(q.overlap(mouse_area)) PS.desk_screen_awake = true;                    // 點滑鼠：螢幕亮起來（使用者 2026-12-17 要求）
		return false;
	}
	// 拿著數字鍵盤點電腦桌特寫：插上電腦，鍵盤放到桌上
	bool on_use(const Point &, const std::string &item_id) override {
		if(item_id != ItemId::keypad || PS.keypad_plugged) return false;
		vm.inventory.remove(item_id);
		PS.keypad_plugged = true;
		return true;
	}
protected:
	void draw_content() override {
		compute_scale();
		const Rectangle &p = panel();
		const double pcx = (p.x1 + p.x2) / 2, pcy = (p.y1 + p.y2) / 2;
		ALLEGRO_TRANSFORM T, old;
		al_copy_transform(&old, al_get_current_transform());
		al_identity_transform(&T);
		al_translate_transform(&T, -(focus.x1 + focus.x2) / 2, -(focus.y1 + focus.y2) / 2);
		al_scale_transform(&T, s, s);
		al_translate_transform(&T, pcx, pcy);
		al_compose_transform(&T, &old);
		// 只畫 focus 那一塊：裁切範圍換算成實際的畫面像素（要經過目前的轉換）
		float cx1 = focus.x1, cy1 = focus.y1, cx2 = focus.x2, cy2 = focus.y2;
		al_transform_coordinates(&T, &cx1, &cy1);
		al_transform_coordinates(&T, &cx2, &cy2);
		int ox, oy, ow, oh;
		al_get_clipping_rectangle(&ox, &oy, &ow, &oh);
		al_set_clipping_rectangle((int)cx1, (int)cy1, (int)(cx2 - cx1) + 1, (int)(cy2 - cy1) + 1);
		al_use_transform(&T);
		draw_desk();
		// 特寫時螢幕亮起來：電腦還沒打開顯示火、風、水（提示密碼 634），打開了顯示雷射圖
		if(vm.flag(GameFlag::computer_on)) draw_laser_map(screen, vm.laser_on("blue_1"), vm.laser_on("blue_2"), vm.laser_on("blue_3"), vm.laser_on("green_1"), vm.laser_on("green_2"), vm.laser_on("red_1"), vm.laser_on("red_2"));
		else if(PS.desk_screen_awake) draw_desk_screen_on(screen);
		else al_draw_filled_rectangle(screen.x1, screen.y1, screen.x2, screen.y2, al_map_rgb(0, 0, 0)); // 一開始全黑，點滑鼠才亮
		al_use_transform(&old);
		al_set_clipping_rectangle(ox, oy, ow, oh);
	}
private:
	void compute_scale() {
		const Rectangle &p = panel();
		const double pad = 30;
		s = std::min((p.x2 - p.x1 - 2 * pad) / (focus.x2 - focus.x1), (p.y2 - p.y1 - 2 * pad) / (focus.y2 - focus.y1));
	}
	Point to_scene(const Point &m) const {
		const Rectangle &p = panel();
		return Point((focus.x1 + focus.x2) / 2 + (m.x - (p.x1 + p.x2) / 2) / s, (focus.y1 + focus.y2) / 2 + (m.y - (p.y1 + p.y2) / 2) / s);
	}
	ViewManager &vm;
	Rectangle focus;
	std::function<void()> draw_desk;
	PickupItem *usb;
	Rectangle usb_area;    // 綠色 USB 在房間畫面上的範圍
	Rectangle keypad_area; // 數字鍵盤在房間畫面上的範圍
	Rectangle screen;      // 螢幕黑色那塊在房間畫面上的範圍
	Rectangle mouse_area;  // 滑鼠在房間畫面上的範圍
	double s = 1;
};
