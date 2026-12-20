// 第 4 面的出口門（星星、黑方片、308 的上半截和鏡子倒影）。
// 這個檔案只給 view/RoomSetup.cpp include（拆檔：2026-12-19，使用者要求整理程式碼），不要單獨編譯或在別的地方 include：
// 裡面用到的東西（PS、make_hotspot、RoomProjection……）都定義在 RoomSetup.cpp 或排在它前面的 .inc 裡，順序不能換。

// 第 4 面左邊的出口門（使用者 2026-12-18 要求）：點門打開特寫，拿純黑方片點門，方片吸附在門上（右邊門把的位置）

// 方片在門上的位置（照使用者 2026-12-18 草圖 IMG_0215）：門把的位置，靠門的右邊、門高一半，
// 中心 x 在門寬 86% 的地方，邊長 = 門寬 0.17

// 第二關（使用者 2026-12-18 草圖 IMG_0219）：出口門星星左邊畫 308 的「上半截」（七段數字的上面那半：上橫、左上、右上、中橫），
// 單看讀不出來；把長方形鏡子平放在門上、右上角對齊星星，鏡子裡的倒影把下半截補齊，就看得到 308。
// 數字的鏡面線 = 星星的高度（門高一半）
struct ExitDigitsLayout { float x0, cell, gap, hh, t, y0; };
static ExitDigitsLayout
exit_digits_layout(float x1, float y1, float x2, float y2) {
	const float w = x2 - x1;
	return {x1 + w * 0.13f, w * 0.17f, w * 0.06f, w * 0.17f, std::max(1.5f, w * 0.03f), y1 + (y2 - y1) * 0.5f};
}
// 308 上半截每一筆畫在哪（使用者 2026-12-18 草圖 IMG_0219）：門上直接畫一部分（┘ ‾ ┐），
// 其他的筆畫翻轉後畫在鏡子上（- | | ┌）。筆畫：a 上橫、f 左上、b 右上、g 中橫（中橫貼在鏡面線上）
enum ExitOwner { ON_DOOR, ON_MIRROR };
struct ExitStroke { int digit; char seg; ExitOwner owner; };
static const ExitStroke exit_strokes[] = {
	{0, 'b', ON_DOOR}, {0, 'g', ON_DOOR}, {0, 'a', ON_MIRROR},                       // 3：門上 ┘，鏡子上 -
	{1, 'a', ON_DOOR}, {1, 'f', ON_MIRROR}, {1, 'b', ON_MIRROR},                     // 0：門上 ‾，鏡子上 | |
	{2, 'a', ON_DOOR}, {2, 'b', ON_DOOR}, {2, 'f', ON_MIRROR}, {2, 'g', ON_MIRROR},  // 8：門上 ┐，鏡子上 ┌
};
// 一筆在「數字空間」的範圍：x 從 cx1 到 cx2，hi / lo 是離鏡面線多高
static void
exit_stroke_box(const ExitDigitsLayout &L, const ExitStroke &st, float &rx1, float &rx2, float &hi, float &lo) {
	const float cx1 = L.x0 + st.digit * (L.cell + L.gap), cx2 = cx1 + L.cell;
	switch(st.seg) {
	case 'a': rx1 = cx1; rx2 = cx2; hi = L.hh; lo = L.hh - L.t; break;
	case 'f': rx1 = cx1; rx2 = cx1 + L.t; hi = L.hh; lo = 0; break;
	case 'b': rx1 = cx2 - L.t; rx2 = cx2; hi = L.hh; lo = 0; break;
	default: rx1 = cx1; rx2 = cx2; hi = L.t * 0.5f; lo = 0; break; // g
	}
}
// 畫屬於 owner 的筆畫；flip = true 畫在鏡面線下面（上下翻過來）
static void
draw_exit_strokes(const ExitDigitsLayout &L, ExitOwner owner, bool flip, ALLEGRO_COLOR c) {
	for(const ExitStroke &st : exit_strokes) {
		if(st.owner != owner) continue;
		float rx1, rx2, hi, lo;
		exit_stroke_box(L, st, rx1, rx2, hi, lo);
		if(flip) al_draw_filled_rectangle(rx1, L.y0 + lo, rx2, L.y0 + hi, c);
		else al_draw_filled_rectangle(rx1, L.y0 - hi, rx2, L.y0 - lo, c);
	}
}
// 長方形鏡子（物品欄圖示、特寫）上畫的筆畫：鏡面上緣 = 平放時貼門的那條邊，右上角 = 星星。
// 照門上的比例換算：門寬 0.08 ~ 0.86 對到鏡面上緣左右，筆畫往下長、深度壓到鏡面高的 0.45
static void
draw_mirror_painted_strokes(float gx1, float gy1, float gx2, float gy2) {
	ExitDigitsLayout L = exit_digits_layout(0, 0, 1, 1); // 以門寬 = 1 的座標算
	L.t = 0.03f; // exit_digits_layout 的最小 1.5 像素在這裡不適用
	L.y0 = 0;
	const float sx = (gx2 - gx1) / 0.78f, sy = (gy2 - gy1) * 0.45f / L.hh;
	for(const ExitStroke &st : exit_strokes) {
		if(st.owner != ON_MIRROR) continue;
		float rx1, rx2, hi, lo;
		exit_stroke_box(L, st, rx1, rx2, hi, lo);
		al_draw_filled_rectangle(gx1 + (rx1 - 0.08f) * sx, gy1 + lo * sy, gx1 + (rx2 - 0.08f) * sx, gy1 + hi * sy, al_map_rgb(40, 40, 46));
	}
}
// 平放在門上的鏡子：上寬下窄反過來（遠的那邊貼著門、比較窄；近的那邊比較寬），上緣 = 鏡面線，右上角 = 星星
static Rectangle
exit_mirror_rect(float x1, float y1, float x2, float y2) {
	const ExitDigitsLayout L = exit_digits_layout(x1, y1, x2, y2);
	const float w = x2 - x1;
	return Rectangle(x1 + w * 0.02f, L.y0, x1 + w * 0.92f, L.y0 + L.hh * 1.4f);
}
static void
draw_exit_flat_mirror(float x1, float y1, float x2, float y2) {
	const ExitDigitsLayout L = exit_digits_layout(x1, y1, x2, y2);
	const float w = x2 - x1;
	const float tx1 = x1 + w * 0.08f, tx2 = x1 + w * 0.86f; // 遠邊（貼門）
	const float bx1 = x1 + w * 0.02f, bx2 = x1 + w * 0.92f; // 近邊
	const float yt = L.y0, yb = L.y0 + L.hh * 1.4f, th = std::max(1.5f, w * 0.03f), fi = std::max(1.5f, w * 0.035f);
	// 鏡面比門的鏡子色深一點，不然平放在同色的門上看不出來
	const ALLEGRO_COLOR blue = al_map_rgb(108, 170, 245), glass = al_map_rgb(205, 232, 240), dark = al_map_rgb(25, 25, 28);
	auto quad = [](float ax, float ay, float bx, float by, float cx_, float cy_, float dx, float dy, ALLEGRO_COLOR c) {
		al_draw_filled_triangle(ax, ay, bx, by, cx_, cy_, c);
		al_draw_filled_triangle(ax, ay, cx_, cy_, dx, dy, c);
	};
	quad(bx1, yb, bx2, yb, bx2, yb + th, bx1, yb + th, dark); // 近邊露出的薄薄厚度
	quad(tx1, yt, tx2, yt, bx2, yb, bx1, yb, blue);
	// 鏡面：遠邊不留藍框（倒影要接著門上的線），左右和近邊留藍框
	const float k = fi / (yb - yt);
	quad(tx1 + fi, yt, tx2 - fi, yt, bx2 - fi - (bx2 - tx2) * k, yb - fi, bx1 + fi + (tx1 - bx1) * k, yb - fi, glass);
	// 倒影：只畫在鏡面範圍內
	int ox, oy, ow, oh;
	al_get_clipping_rectangle(&ox, &oy, &ow, &oh);
	al_set_clipping_rectangle((int)tx1, (int)yt, (int)(tx2 - tx1), (int)(yb - fi - yt));
	draw_exit_strokes(L, ON_DOOR, true, al_map_rgb(70, 80, 88));   // 門上筆畫的倒影
	draw_exit_strokes(L, ON_MIRROR, true, al_map_rgb(40, 40, 46));  // 畫在鏡子上的筆畫（平放後剛好在翻轉的位置）
	al_set_clipping_rectangle(ox, oy, ow, oh);
	// 鏡子上的筆畫倒映回門上，補齊上半截，整個看起來就是 308（使用者草圖右圖）
	draw_exit_strokes(L, ON_MIRROR, false, al_map_rgb(70, 80, 88));
}

static Rectangle
exit_piece_rect(double x1, double y1, double x2, double y2) {
	const double w = x2 - x1, cx = x1 + w * 0.86, cy = y1 + (y2 - y1) * 0.5, r = w * 0.12;
	return Rectangle(cx - r, cy - r, cx + r, cy + r);
}

// 門關著：畫吸在門上的黑方片。門開了（使用者 2026-12-18 要求向內開）：門口變成深色的洞，
// 門板以右邊為軸往裡面轉開（使用者 2026-12-18 指正方向），畫成右邊一片窄的梯形（離玩家比較遠，所以外緣上下都縮短），方片跟著門板轉到裡面
// 出口門上黑方片要吸的位置畫一顆五角星（使用者 2026-12-18 要求，提示磁鐵要吸在這裡）：
// 中心跟黑方片一樣，外接圓半徑 r
static void
draw_exit_star(float cx, float cy, float r) {
	float pts[20];
	for(int i = 0; i < 10; ++i) {
		const float a = -ALLEGRO_PI / 2 + i * ALLEGRO_PI / 5, rr = (i % 2 == 0) ? r : r * 0.42f;
		pts[i * 2] = cx + rr * std::cos(a);
		pts[i * 2 + 1] = cy + rr * std::sin(a);
	}
	const ALLEGRO_COLOR fill = al_map_rgb(60, 60, 68);
	for(int i = 0; i < 10; ++i) {
		const int j = (i + 1) % 10;
		al_draw_filled_triangle(cx, cy, pts[i * 2], pts[i * 2 + 1], pts[j * 2], pts[j * 2 + 1], fill);
	}
}

static void
draw_exit_door_piece(double x1, double y1, double x2, double y2) {
	const float w = (float)(x2 - x1), h = (float)(y2 - y1);
	if(!PS.exit_door_open) {
		draw_exit_strokes(exit_digits_layout((float)x1, (float)y1, (float)x2, (float)y2), ON_DOOR, false, al_map_rgb(40, 40, 46));
		if(PS.exit_mirror_on) draw_exit_flat_mirror((float)x1, (float)y1, (float)x2, (float)y2);
		if(!PS.exit_piece_on) draw_exit_star((float)(x1 + w * 0.86), (float)(y1 + h * 0.5), w * 0.085f);
		else draw_black_cube((float)(x1 + w * 0.86), (float)(y1 + h * 0.5), w * 0.17f);
		return;
	}
	const float X1 = (float)x1, Y1 = (float)y1, X2 = (float)x2, Y2 = (float)y2;
	const ALLEGRO_COLOR color = al_map_rgb(0xEC, 0xFF, 0xFF), edge = door_edge_color(color);
	// 照使用者 2026-12-18 草圖 IMG_0216（只是示意，要用正常比例）：門往房間裡（玩家這邊）打開快 90 度，鉸鏈在左邊，
	// 門板畫成門口左邊一片窄的四邊形，外緣離玩家比較近所以上下都比門高一點（跟魔方陣小門同樣畫法）。
	// 看到的是門背面，黑方片在另一面所以看不到（使用者要求）。門口是白的（外面的光，使用者 2026-12-20 要求，原本是黑的）
	al_draw_filled_rectangle(X1, Y1, X2, Y2, al_map_rgb(255, 255, 255));
	al_draw_rectangle(X1, Y1, X2, Y2, edge, 2);
	const float ow = w * 0.38f, grow = h * 0.07f;
	draw_quad({X1, Y1, X1 - ow, Y1 - grow, X1 - ow, Y2 + grow, X1, Y2}, color, edge, 2);
	draw_quad({X1 - ow - 4, Y1 - grow + 1, X1 - ow, Y1 - grow, X1 - ow, Y2 + grow, X1 - ow - 4, Y2 + grow - 1}, al_map_rgb(190, 210, 210), edge, 1); // 門的厚度
}

class ExitDoorCloseup : public Closeup
{
public:
	ExitDoorCloseup(ViewManager &vm, ALLEGRO_COLOR color) : vm(vm), color(color) {}
	// 關掉特寫時，平放在門上的鏡子收回物品欄（使用者 2026-12-18 要求）
	void on_close() override {
		if(PS.exit_mirror_on) { PS.exit_mirror_on = false; vm.inventory.add(ItemId::hand_mirror); }
	}
	// 拿黑方片點門：從物品欄拿掉，吸在門上
	bool on_use(const Point &m, const std::string &item_id) override {
		if(PS.exit_door_open || !m.overlap(door)) return false;
		// 長方形鏡子：平放在門上，右上角對齊星星（第二關）
		if(item_id == ItemId::hand_mirror && !PS.exit_mirror_on) {
			vm.inventory.remove(item_id);
			PS.exit_mirror_on = true;
			return true;
		}
		if(item_id != ItemId::black_cube || PS.exit_piece_on) return false;
		// 只有點在星星那塊才吸上去（使用者 2026-12-18 要求），點門的其他地方什麼都不顯示
		if(!m.overlap(exit_piece_rect(door.x1, door.y1, door.x2, door.y2))) return false;
		vm.inventory.remove(item_id);
		PS.exit_piece_on = true;
		return true;
	}
	// 方片吸上去之後再點方片：門向內打開（特寫不關）；門打開之後再點門：逃脫成功（使用者 2026-12-18 要求，跳到結束畫面）；
	// 其他地方點一下關掉特寫
	bool on_click(const Point &m) override {
		if(PS.exit_door_open && m.overlap(door)) {
			vm.escape_requested = true;
			return false;
		}
		if(PS.exit_piece_on && !PS.exit_door_open && m.overlap(exit_piece_rect(door.x1, door.y1, door.x2, door.y2))) {
			PS.exit_door_open = true;
			if(PS.exit_mirror_on) { PS.exit_mirror_on = false; vm.inventory.add(ItemId::hand_mirror); } // 門打開前鏡子收回物品欄
			return false;
		}
		// 點平放在門上的鏡子：拿回物品欄
		if(PS.exit_mirror_on && !PS.exit_door_open && m.overlap(exit_mirror_rect((float)door.x1, (float)door.y1, (float)door.x2, (float)door.y2))) {
			PS.exit_mirror_on = false;
			vm.inventory.add(ItemId::hand_mirror);
			return false;
		}
		return true;
	}
protected:
	void draw_content() override {
		const Rectangle &p = panel();
		const double ph = p.y2 - p.y1, cx = (p.x1 + p.x2) / 2;
		// 門比三原色圖特寫的門小一點、稍微往右放，留空間給打開時往左轉出來的門板
		const double dh = ph * 0.76, dw = dh * 0.42;
		const double y1 = p.y1 + (ph - dh) / 2;
		door = Rectangle(cx - dw / 2 + dw * 0.2, y1, cx + dw / 2 + dw * 0.2, y1 + dh);
		const Quad d{Point(door.x1, door.y1), Point(door.x2, door.y1), Point(door.x2, door.y2), Point(door.x1, door.y2)};
		draw_face(d[0], d[1], d[2], d[3], color, door_edge_color(color), 0, 6);
		draw_exit_door_piece(door.x1, door.y1, door.x2, door.y2);
	}
private:
	ViewManager &vm;
	ALLEGRO_COLOR color;
	Rectangle door;
};
