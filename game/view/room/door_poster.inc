// 隔間門背面的光的三原色圖、數字鍵盤和元素卡片道具。
// 這個檔案只給 view/RoomSetup.cpp include（拆檔：2026-12-19，使用者要求整理程式碼），不要單獨編譯或在別的地方 include：
// 裡面用到的東西（PS、make_hotspot、RoomProjection……）都定義在 RoomSetup.cpp 或排在它前面的 .inc 裡，順序不能換。

// ---------------------------------------------------------------------------
// 隔間門背面（鏡子色那面，朝隔間二）貼的光的三原色圖（使用者 2026-12-16 給的圖，背景已去掉成透明）。
// 關著時在第 5 面、第 6 面看得到；門往隔間一轉開後，第 2、3、5、6 面看到的門板都是這一面，所以都貼。
// 點圖會打開特寫（DoorLightCloseup），放大看貼著三原色圖的門。
// ---------------------------------------------------------------------------
static const char *door_light_path = "./assets/image/door5_light.png";
static double door_light_frac = 0.4; // 圖高 / 門高：圖寬等於門寬，用正面看的門（第 5 面）的大小算，build_room_views 裡設定
static const ALLEGRO_COLOR &door_back_color() { static const ALLEGRO_COLOR c = al_map_rgb(0xEC, 0xFF, 0xFF); return c; }

using Quad = std::array<Point, 4>; // 門板四邊形：上緣兩點（p0 p1）、下緣兩點（p2 p3），p0 p3 一邊、p1 p2 另一邊

static Point quad_lerp(const Point &a, const Point &b, double k) { return Point(a.x + (b.x - a.x) * k, a.y + (b.y - a.y) * k); }

// 圖在門板上的四邊形（寬度等於門寬、上下置中），左右照畫面左右排，圖不會左右顛倒
static Quad
door_light_quad(Quad d) {
	if(d[1].x < d[0].x) { std::swap(d[0], d[1]); std::swap(d[3], d[2]); }
	const double k1 = 0.5 - door_light_frac / 2, k2 = 0.5 + door_light_frac / 2;
	return Quad{quad_lerp(d[0], d[3], k1), quad_lerp(d[1], d[2], k1), quad_lerp(d[1], d[2], k2), quad_lerp(d[0], d[3], k2)};
}

static Rectangle
quad_bounds(const Quad &q) {
	double x1 = q[0].x, y1 = q[0].y, x2 = x1, y2 = y1;
	for(const Point &p : q) { x1 = std::min(x1, p.x); y1 = std::min(y1, p.y); x2 = std::max(x2, p.x); y2 = std::max(y2, p.y); }
	return Rectangle(x1, y1, x2, y2);
}

// 海報左上角（畫面上的左上）翹起來的那一角：sorted 是左右照畫面排好的門板，回傳折線的兩端 a（上緣）、b（左緣）
static Quad
door_sorted(Quad d) {
	if(d[1].x < d[0].x) { std::swap(d[0], d[1]); std::swap(d[3], d[2]); }
	return d;
}
static constexpr double poster_corner_k = 0.12; // 翹起的那角：沿上緣佔門寬的比例（沿左緣用同樣的長度）
static void
poster_corner(const Quad &s, Point &a, Point &b) {
	a = quad_lerp(s[0], s[1], poster_corner_k);
	const double top_len = std::hypot(s[1].x - s[0].x, s[1].y - s[0].y), left_len = std::hypot(s[3].x - s[0].x, s[3].y - s[0].y);
	b = quad_lerp(s[0], s[3], std::min(0.4, poster_corner_k * std::max(top_len, 8.0) / std::max(left_len, 1.0)));
}
// 點撕海報的範圍：左上角那個翹起來的角（比畫出來的大一點，好點）
static Rectangle
poster_corner_rect(const Quad &d) {
	const Quad s = door_sorted(d);
	Point a, b;
	poster_corner(s, a, b);
	const double pad = 6;
	return Rectangle(std::min(s[0].x, b.x) - pad, std::min(s[0].y, a.y) - pad, std::max(a.x, b.x) + pad, std::max(a.y, b.y) + pad);
}

// 把海報貼在門板 d 上（切成直條，門板是斜的時圖不會沿對角線折到）；圖會蓋到門框和門把，所以再重畫門框、門把（knob）
// peeled：海報已經撕下來了，什麼都不畫（看到的是門本身的鏡子色）
// corner：左上角翹起來（只有特寫裡才看得到，房間遠景是完整的海報；使用者 2026-12-16 要求）
static void
draw_door_light(const Quad &d, float thickness, bool knob, bool peeled, bool corner = false) {
	if(peeled) return;
	ALLEGRO_BITMAP *img = ImageCenter::get_instance()->get(door_light_path);
	if(!img) return;
	// 海報的背景：咖啡色（和第 3 面的門一樣 #C8A27A），跟門一樣大、鋪滿整扇門（使用者 2026-12-16 要求）；
	// 左上角翹起一角，露出底下的鏡子色門，點那一角可以把海報撕下來（使用者 2026-12-16 草圖）
	const Quad sd = door_sorted(d);
	Point ca = sd[0], cb = sd[0];
	if(corner) poster_corner(sd, ca, cb);
	const ALLEGRO_COLOR brown = al_map_rgb(0xC8, 0xA2, 0x7A);
	// 切掉左上角的五邊形（凸的），用三個三角形畫
	al_draw_filled_triangle(ca.x, ca.y, sd[1].x, sd[1].y, sd[2].x, sd[2].y, brown);
	al_draw_filled_triangle(ca.x, ca.y, sd[2].x, sd[2].y, sd[3].x, sd[3].y, brown);
	al_draw_filled_triangle(ca.x, ca.y, sd[3].x, sd[3].y, cb.x, cb.y, brown);
	const Quad q = door_light_quad(d);
	const float iw = al_get_bitmap_width(img), ih = al_get_bitmap_height(img);
	const ALLEGRO_COLOR white = al_map_rgb(255, 255, 255);
	const int n = 24;
	std::vector<ALLEGRO_VERTEX> v;
	for(int i = 0; i < n; ++i) {
		const double s1 = (double)i / n, s2 = (double)(i + 1) / n;
		const Point a1 = quad_lerp(q[0], q[1], s1), a2 = quad_lerp(q[0], q[1], s2), b2 = quad_lerp(q[3], q[2], s2), b1 = quad_lerp(q[3], q[2], s1);
		const float u1 = iw * s1, u2 = iw * s2;
		v.push_back({(float)a1.x, (float)a1.y, 0, u1, 0, white});
		v.push_back({(float)a2.x, (float)a2.y, 0, u2, 0, white});
		v.push_back({(float)b2.x, (float)b2.y, 0, u2, ih, white});
		v.push_back({(float)a1.x, (float)a1.y, 0, u1, 0, white});
		v.push_back({(float)b2.x, (float)b2.y, 0, u2, ih, white});
		v.push_back({(float)b1.x, (float)b1.y, 0, u1, ih, white});
	}
	al_draw_prim(v.data(), nullptr, img, 0, (int)v.size(), ALLEGRO_PRIM_TRIANGLE_LIST);
	// 翹起來的那一角：沿折線 ca-cb 往內翻，翻過來看到海報背面（淺米色），露出的角落是門的鏡子色
	const ALLEGRO_COLOR edge = door_edge_color(brown);
	if(corner) {
		const Point fold(ca.x + cb.x - sd[0].x, ca.y + cb.y - sd[0].y);
		al_draw_filled_triangle(ca.x, ca.y, cb.x, cb.y, fold.x, fold.y, al_map_rgb(238, 226, 200));
		al_draw_triangle(ca.x, ca.y, cb.x, cb.y, fold.x, fold.y, edge, 1.5);
	}
	draw_face(d[0], d[1], d[2], d[3], al_map_rgba(0, 0, 0, 0), door_edge_color(door_back_color()), 0, thickness);
	if(knob) { // 和 draw_door_panel 一樣的位置
		const Point top = quad_lerp(d[0], d[1], 0.85), bot = quad_lerp(d[3], d[2], 0.85);
		al_draw_filled_circle((top.x + bot.x) / 2, (top.y + bot.y) / 2, std::max(2.0, std::abs(d[1].x - d[0].x) * 0.05), edge);
	}
}

// 隔間門板在畫面上的四邊形
//   open = false：關著的門（a 是正面門的範圍；shape 有 8 個數字時是側牆上的門）
//   open = true：打開後的門板（各視角的畫法見 make_room_door）
static Quad
door_panel_quad(const ViewManager &VM, bool in_room1, bool open, const Rectangle &a, const std::vector<float> &shape) {
	Quad q;
	if(shape.size() == 8) for(int i = 0; i < 4; ++i) q[i] = Point(shape[2 * i], shape[2 * i + 1]);
	else q = Quad{Point(a.x1, a.y1), Point(a.x2, a.y1), Point(a.x2, a.y2), Point(a.x1, a.y2)};
	if(!open) return q;
	const Rectangle f = VM.front_wall();
	const double w = a.x2 - a.x1, h = a.y2 - a.y1;
	if(shape.size() != 8) {
		if(in_room1) {
			// 隔間一的正面門（第 3 面）：鉸鏈在左邊（靠東邊角落），門板轉 90 度貼在左邊側牆（東牆）上，
			// 上下緣跟著側牆的透視（使用者 2026-12-16 的草圖）；門高是牆高的 2/3，和關著的門一樣
			const double door_h = 2.0 / 3.0, t_end = 1;
			return Quad{VM.room_point(0, 0, door_h), VM.room_point(t_end, 0, door_h), VM.room_point(t_end, 0, 0), VM.room_point(0, 0, 0)};
		}
		// 隔間二的正面門（第 5 面）：鉸鏈在右邊（東邊），門板往後（隔間一那邊）轉開，從門口看到一條往遠處縮的門板
		const double ex = a.x2 - w * 0.2;
		return Quad{Point(a.x2, a.y1), Point(ex, a.y1 + h * 0.06), Point(ex, a.y2 - h * 0.03), Point(a.x2, a.y2)};
	}
	if(in_room1) {
		// 隔間一的側牆門（第 2 面右邊）：鉸鏈在遠的那邊（東邊角落），門板轉到房間裡，和正面牆平行、貼在右邊角落前面
		const double door_w = (f.x2 - f.x1) * 0.18;
		return Quad{q[0], Point(q[0].x - door_w, q[0].y), Point(q[3].x - door_w, q[3].y), q[3]};
	}
	// 隔間二的側牆門（第 6 面左邊）：照使用者 2026-12-16 的示意圖，打開的門板和正面牆平行，
	// 從畫面左邊到正面牆的左邊（角落），上緣是門高、下緣對齊正面牆的地板線
	const double top = f.y2 - 2.0 / 3.0 * (f.y2 - f.y1);
	return Quad{Point(f.x1, top), Point(0.0, top), Point(0.0, f.y2), Point(f.x1, f.y2)};
}

// 隔間門只開 45 度（往隔間一）時門板在畫面上的四邊形（使用者 2026-12-17 要求）：p0 p3 是鉸鏈那邊、p1 p2 是外側邊。
// 用房間座標算：門寬在正面牆上是 wd（u 的單位），轉到深度方向時乘上 k（層架底面是正方形：u 的 corner_w 對應 t 的 corner_d），
// 45 度就是 u、t 方向各走 cos 45 度。全開的樣子還是用 door_panel_quad。
// 在隔間二看門板在牆的另一邊（t < 0 或 u < 0），畫的時候要裁在門口裡面（door_half_clip）。
static Quad
door_half_quad(const ViewManager &VM, bool in_room1, const Rectangle &a, const std::vector<float> &shape) {
	const Rectangle f = VM.front_wall();
	const double fw = f.x2 - f.x1, k = 0.5 / 0.09, c = std::sqrt(0.5), dh = 2.0 / 3.0;
	auto panel = [&VM, dh](double t0, double u0, double t1, double u1) {
		return Quad{VM.room_point(t0, u0, dh), VM.room_point(t1, u1, dh), VM.room_point(t1, u1, 0), VM.room_point(t0, u0, 0)};
	};
	if(shape.size() != 8) {
		const double wd = (a.x2 - a.x1) / fw;
		if(in_room1) { // 第 3 面：鉸鏈在門的左邊，外側往玩家這邊、往右轉 45 度
			const double uh = (a.x1 - f.x1) / fw;
			return panel(0, uh, wd * c * k, uh + wd * c);
		}
		// 第 5 面：鉸鏈在門的右邊，外側往牆後面（隔間一）、往左轉。照實際的 45 度門板會把整個門口擋住，看不出和關著的差別，
		// 所以外側邊只畫到門口寬度的 45% 那裡，左邊露出後面的隔間一
		const double uh = (a.x2 - f.x1) / fw;
		return panel(0, uh, -wd * c * k * 0.5, uh - wd * 0.55);
	}
	if(in_room1) // 第 2 面右邊側牆的門：鉸鏈在角落（t = 0），關著時外側在 t = 1，全開時往左 0.18；45 度在中間
		return panel(0, 1, c, 1 - 0.18 * c);
	// 第 6 面左邊側牆的門（照使用者 2026-12-17 的示意圖）：和全開一樣從正面牆的左邊（角落）到畫面左邊，上緣是門高的水平線，
	// 但下緣從角落的地板線往左下斜（門板轉了 45 度，靠玩家那邊比較近、比較低），左下角蓋到地板上
	const double top = f.y2 - dh * (f.y2 - f.y1), drop = f.x1 * 0.47;
	return Quad{Point(f.x1, top), Point(0.0, top), Point(0.0, f.y2 + drop), Point(f.x1, f.y2)};
}

// 第 5 面：45 度的門板在牆後面，只畫在門口範圍裡（第 6 面照示意圖畫，不用裁）
static Rectangle
door_half_clip(const Rectangle &a) {
	return a;
}

// 門背面海報的特寫熱點（點圖開特寫，在特寫裡點左上角撕海報）：關著的門上那組在第 5、6 面，打開的門板上那組在第 2、3 面；
// 門開了只開打開的那組，海報撕掉後全部關掉
static void
refresh_door_poster_hotspots(ViewManager &VM) {
	const bool open = VM.flag(GameFlag::door12), peeled = VM.flag(GameFlag::poster_peeled);
	for(const char *v : {"R2_N", "R2_E"}) {
		VM.set_hotspot_enabled(v, "door_light_closed", !open && !peeled);
	}
	for(const char *v : {"R1_S", "R1_E"}) {
		VM.set_hotspot_enabled(v, "door_light_open", open && !peeled);
		// 海報撕掉後，點打開的門板切換全開 / 45 度（熱點範圍跟著門板現在的位置）
		const bool half = VM.flag(GameFlag::door12_half);
		VM.set_hotspot_enabled(v, "door_swing_full", open && peeled && !half);
		VM.set_hotspot_enabled(v, "door_swing_half", open && peeled && half);
	}
}

// 點門板：在全開和 45 度之間切換（使用者 2026-12-17 要求）
// 紅色雷射開著時，門開 45 度用 red_2（被門反射），全開用 red_1；red_2 時第 3 面雷射箱的紅燈亮（使用者 2026-12-17 要求）
static void
update_red_pattern(ViewManager &VM) {
	if(!VM.laser_on("red_1") && !VM.laser_on("red_2")) return;
	const bool half = VM.flag(GameFlag::door12) && VM.flag(GameFlag::door12_half);
	VM.set_laser("red_1", !half);
	VM.set_laser("red_2", half);
	PS.laser_box_lit[1] = half;
}

static void
toggle_door_half(ViewManager &VM) {
	VM.set_flag(GameFlag::door12_half, !VM.flag(GameFlag::door12_half));
	refresh_door_poster_hotspots(VM);
	update_red_pattern(VM);
	check_laser_box(VM);
}

// 把門打開：設旗標，並切換海報的熱點
static void
open_room_door(ViewManager &VM) {
	VM.set_flag(GameFlag::door12);
	refresh_door_poster_hotspots(VM);
}

// 撕下門背面的三原色海報：門露出鏡子色，海報放進物品欄（使用者 2026-12-16 要求）
static void
peel_door_poster(ViewManager &VM) {
	VM.set_flag(GameFlag::poster_peeled);
	VM.inventory.add(ItemId::color_poster);
	refresh_door_poster_hotspots(VM);
}

// 三原色海報道具：物品欄圖示是咖啡色底的小海報，中間是三原色圖
// 數字鍵盤（隔間二東南角層架下面數來第二層）：房間裡的樣子由層架畫，這裡畫物品欄圖示（黑色鍵盤 + 一條線）
static std::unique_ptr<PickupItem>
make_keypad_item() {
	return make_simple_item(ItemId::keypad, "Keypad", al_map_rgb(25, 25, 28), [](const Rectangle &r) {
		const float h = (r.y2 - r.y1) * 0.7f, w = h * 0.62f, cx = (r.x1 + r.x2) / 2 - w * 0.2f, cy = (r.y1 + r.y2) / 2;
		const float x1 = cx - w / 2, y1 = cy - h / 2, x2 = cx + w / 2, y2 = cy + h / 2;
		// 線：從鍵盤上緣往右繞下來
		al_draw_line(cx, y1, cx, y1 - 3, al_map_rgb(10, 10, 10), 2);
		al_draw_line(cx, y1 - 3, x2 + w * 0.45f, y1 - 3, al_map_rgb(10, 10, 10), 2);
		al_draw_line(x2 + w * 0.45f, y1 - 3, x2 + w * 0.45f, y2, al_map_rgb(10, 10, 10), 2);
		al_draw_filled_rectangle(x2 + w * 0.45f - 2.5f, y2, x2 + w * 0.45f + 2.5f, y2 + 5, al_map_rgb(160, 160, 165));
		al_draw_filled_rounded_rectangle(x1, y1, x2, y2, 3, 3, al_map_rgb(25, 25, 28));
		const float kw = (x2 - x1 - 4) / 4, kh = (y2 - y1 - 7) / 5;
		for(int row = 0; row < 5; ++row)
			for(int c = 0; c < 4; ++c)
				al_draw_filled_rectangle(x1 + 2 + kw * c + 0.8f, y1 + 5 + kh * row + 0.8f, x1 + 2 + kw * (c + 1) - 0.8f, y1 + 5 + kh * (row + 1) - 0.8f,
					al_map_rgb(85, 85, 90));
		al_draw_filled_circle(x2 - 3, y1 + 2.5f, 1, al_map_rgb(60, 220, 80));
	}, [](ViewManager &vm) { vm.get_view("R2_E")->keypad_right = false; vm.get_view("R2_S")->keypad_left = false; }); // 撿走後兩個視角的層架都不畫鍵盤
}

// 元素卡片（綠色抽屜裡）：物品欄圖示畫縮小的卡片
static std::unique_ptr<PickupItem>
make_element_card_item() {
	return make_simple_item(ItemId::element_card, "Element Card", al_map_rgb(250, 248, 238), [](const Rectangle &r) {
		const double w = (r.x2 - r.x1) * 0.85;
		draw_element_card(icon_box(r, w, w / 1.6));
	});
}

// 三原色海報（從門上撕下來的）的特寫：物品欄點兩下打開，咖啡色底、中間放大的三原色圖，點哪裡都關掉
// 三原色海報的特寫（物品欄點兩下）：點海報翻面（使用者 2026-12-18 要求），背面用膠帶黏著銀色的櫃子鑰匙，
// 翻到背面點鑰匙才會進物品欄；點海報外面關掉
class ColorPosterCloseup : public Closeup
{
public:
	ColorPosterCloseup(ViewManager &vm, PickupItem *key) : vm(vm), key(key) {}
	void on_open() override { back = false; }
	bool on_click(const Point &m) override {
		const Rectangle q(m.x, m.y, m.x, m.y);
		if(!poster.overlap(q)) return true;
		if(back && key && !key->taken() && key_area.overlap(q)) { key->pick_up(vm); return false; }
		back = !back;
		return false;
	}
protected:
	void draw_content() override {
		const Rectangle &p = panel();
		const double ph = p.y2 - p.y1, cx = (p.x1 + p.x2) / 2, cy = (p.y1 + p.y2) / 2 - ph * 0.03;
		const double h = ph * 0.8, w = h * 0.6;
		const float x1 = cx - w / 2, y1 = cy - h / 2, x2 = cx + w / 2, y2 = cy + h / 2;
		poster = Rectangle(x1, y1, x2, y2);
		const ALLEGRO_COLOR brown = al_map_rgb(0xC8, 0xA2, 0x7A);
		if(!back) {
			al_draw_filled_rectangle(x1, y1, x2, y2, brown);
			ALLEGRO_BITMAP *img = ImageCenter::get_instance()->get(door_light_path);
			if(img) {
				const float iw = al_get_bitmap_width(img), ih = al_get_bitmap_height(img), dh = w * ih / iw;
				al_draw_scaled_bitmap(img, 0, 0, iw, ih, x1, cy - dh / 2, w, dh, 0);
			}
		} else {
			// 背面：比較淡的紙色，鑰匙還在就畫在中間，兩條半透明膠帶斜貼在鑰匙上
			al_draw_filled_rectangle(x1, y1, x2, y2, al_map_rgb(196, 170, 135)); // 比正面暗一點的紙背，銀色鑰匙才看得清楚
			const float kw = w * 0.9f;
			key_area = Rectangle(cx - kw / 2, cy - kw / 2, cx + kw / 2, cy + kw / 2);
			if(key && !key->taken()) {
				key->draw_icon(key_area);
				// 一條半透明膠帶，從左上斜貼到右下，壓在鑰匙中間（使用者 2026-12-18 要求只貼一條）
				const float ky = cy;
				al_draw_line(cx - kw * 0.2f, ky - kw * 0.16f, cx + kw * 0.2f, ky + kw * 0.16f, al_premul_rgba(250, 248, 230, 110), kw * 0.1f);
			}
		}
		al_draw_rectangle(x1, y1, x2, y2, door_edge_color(brown), 3);
		draw_scaled_text(cx, p.y2 - ph * 0.055, ph * 0.05, al_map_rgb(120, 120, 120), "Click the poster to flip it");
	}
private:
	ViewManager &vm;
	PickupItem *key;
	bool back = false;
	Rectangle poster, key_area;
};

// 元素卡片的特寫：在框中間放大畫卡片，點哪裡都關掉
class ElementCardCloseup : public Closeup
{
public:
	bool on_click(const Point &) override { return true; }
protected:
	void draw_content() override {
		const Rectangle &p = panel();
		const double pw = p.x2 - p.x1, ph = p.y2 - p.y1;
		double w = pw * 0.8, h = w / 1.6;
		if(h > ph * 0.8) { h = ph * 0.8; w = h * 1.6; }
		const double cx = (p.x1 + p.x2) / 2, cy = (p.y1 + p.y2) / 2;
		draw_element_card(Rectangle(cx - w / 2, cy - h / 2, cx + w / 2, cy + h / 2));
	}
};

static std::unique_ptr<PickupItem>
make_color_poster_item() {
	return make_simple_item(ItemId::color_poster, "Color Poster", al_map_rgb(0xC8, 0xA2, 0x7A), [](const Rectangle &r) {
		const double h = (r.y2 - r.y1) * 0.8, w = h * 0.6, cx = (r.x1 + r.x2) / 2, cy = (r.y1 + r.y2) / 2;
		const float x1 = cx - w / 2, y1 = cy - h / 2, x2 = cx + w / 2, y2 = cy + h / 2;
		al_draw_filled_rectangle(x1, y1, x2, y2, al_map_rgb(0xC8, 0xA2, 0x7A));
		ALLEGRO_BITMAP *img = ImageCenter::get_instance()->get(door_light_path);
		if(img) {
			const float iw = al_get_bitmap_width(img), ih = al_get_bitmap_height(img), dh = w * ih / iw;
			al_draw_scaled_bitmap(img, 0, 0, iw, ih, x1, cy - dh / 2, w, dh, 0);
		}
		al_draw_rectangle(x1, y1, x2, y2, door_edge_color(al_map_rgb(0xC8, 0xA2, 0x7A)), 1.5);
	});
}

// 貼著三原色圖的門的特寫：放大畫一扇鏡子色的門，中間貼三原色圖（使用者 2026-12-16 要求「可以特寫貼著三色圖的門」）
