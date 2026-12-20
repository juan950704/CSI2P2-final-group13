// 可以撿的道具（USB、電池、感應磁扣、遙控器、剪刀、手鏡、數字方塊、鑰匙、三角鏡）和它們的特寫，以及隔間門、層架保險箱的畫法。
// 這個檔案只給 view/RoomSetup.cpp include（拆檔：2026-12-19，使用者要求整理程式碼），不要單獨編譯或在別的地方 include：
// 裡面用到的東西（PS、make_hotspot、RoomProjection……）都定義在 RoomSetup.cpp 或排在它前面的 .inc 裡，順序不能換。

// ---------------------------------------------------------------------------
// 可以撿的道具（都繼承 PickupItem，見 Item.h）
// ---------------------------------------------------------------------------

/**
 * @brief 只差在 id、名稱、顏色和物品欄圖示的道具，共用這一個類別（2026-12-19 整理程式碼：原本每種道具各寫一個類別）。
 * @details icon 畫物品欄圖示（給格子的範圍 r）；on_pick 是撿起來之後要額外做的事，可以不給。
 * 房間裡的樣子要自己畫的道具（電池、遙控器）還是各自繼承 PickupItem。新增道具時，寫一個 make_xxx_item() 回傳 make_simple_item(...) 就好。
 */
class SimpleItem : public PickupItem
{
public:
	using IconFn = std::function<void(const Rectangle &)>;
	using PickFn = std::function<void(ViewManager &)>;
	SimpleItem(const std::string &id, const std::string &name, ALLEGRO_COLOR color, IconFn icon, PickFn on_pick = nullptr)
		: PickupItem(id, name, color), icon(std::move(icon)), on_pick(std::move(on_pick)) {}
	void draw_icon(const Rectangle &r) const override { if(icon) icon(r); else PickupItem::draw_icon(r); }
protected:
	void on_picked_up(ViewManager &vm) override { if(on_pick) on_pick(vm); }
private:
	IconFn icon;
	PickFn on_pick;
};
static std::unique_ptr<PickupItem>
make_simple_item(const std::string &id, const std::string &name, ALLEGRO_COLOR color, SimpleItem::IconFn icon, SimpleItem::PickFn on_pick = nullptr) {
	return std::make_unique<SimpleItem>(id, name, color, std::move(icon), std::move(on_pick));
}

// 在格子 r 的正中間放一個寬 w、高 h 的長方形（很多道具圖示都這樣置中）
static Rectangle
icon_box(const Rectangle &r, double w, double h) {
	const double cx = (r.x1 + r.x2) / 2, cy = (r.y1 + r.y2) / 2;
	return Rectangle(cx - w / 2, cy - h / 2, cx + w / 2, cy + h / 2);
}

/**
 * @brief USB（紅、綠…）：房間裡的樣子由層架或電腦桌畫，這裡只負責物品欄圖示；hide 讓房間撿走後不要再畫它。
 */
static std::unique_ptr<PickupItem>
make_usb_item(const std::string &id, const std::string &name, ALLEGRO_COLOR head, ALLEGRO_COLOR head_dark,
	SimpleItem::PickFn hide) {
	return make_simple_item(id, name, head, [head, head_dark](const Rectangle &r) { draw_usb_icon(r, head, head_dark); }, std::move(hide));
}

/**
 * @brief 電池（使用者 2026-12-16 要求）：一顆 3 號電池，橫躺在第 1 面的地上，大小和電池座的凹槽吻合。
 * @details 房間裡的大小用「牆高」當單位：電池座（第 2 面那個）高 0.085，凹槽佔 90%，所以電池長 0.07、粗 0.07 x 0.3。
 * 橫躺的方向是左右（u），換算成 u 要乘上正面牆的高 / 寬。
 */
class BatteryItem : public PickupItem
{
public:
	static constexpr double length_h = 0.07, thick_ratio = 0.3; // 長度（牆高的比例）、粗細／長度
	BatteryItem(const std::string &id = ItemId::battery, const std::string &name = "Battery")
		: PickupItem(id, name, al_map_rgb(40, 70, 160)) {}
	bool draws_itself() const override { return true; }

	// 電池躺在地上的範圍：深度 t、左邊在 u，回傳畫面上的長方形（左、上、右、下），房間和熱點都用這個
	static Rectangle floor_rect(const ViewManager &vm, double t, double u) {
		const Rectangle f = vm.front_wall();
		const double len_u = length_h * (f.y2 - f.y1) / (f.x2 - f.x1);
		const Point a = vm.room_point(t, u, 0), b = vm.room_point(t, u + len_u, 0);
		const double d = (b.x - a.x) * thick_ratio; // 粗細（畫面上）
		return Rectangle(a.x, a.y - d, b.x, a.y);
	}
	void draw_in_room(const ViewManager &, const std::string &, const Rectangle &area) const override {
		// 熱點範圍比電池大一圈（好點），電池本身在中間
		draw_battery(Rectangle(area.x1 + pad, area.y1 + pad, area.x2 - pad, area.y2 - pad), true);
	}
	void draw_icon(const Rectangle &r) const override {
		const double w = (r.x2 - r.x1) * 0.72, h = w * thick_ratio;
		const double cx = (r.x1 + r.x2) / 2, cy = (r.y1 + r.y2) / 2;
		draw_battery(Rectangle(cx - w / 2, cy - h / 2, cx + w / 2, cy + h / 2), false);
	}
	static constexpr double pad = 8; // 熱點比電池多出來的邊

	// 橫躺的電池（正極在右邊）：藍色的身體、銀色的正極那端和凸點、左端一個平平的負極，地上加一點影子
	static void draw_battery(const Rectangle &r, bool shadow) {
		const double w = r.x2 - r.x1, h = r.y2 - r.y1, rad = h * 0.25;
		const double nub = w * 0.05, body_x2 = r.x2 - nub;      // 正極凸點的長度
		const double cap_x1 = body_x2 - w * 0.2;                // 銀色正極那段
		const ALLEGRO_COLOR dark = al_map_rgb(20, 20, 20);
		if(shadow) al_draw_filled_ellipse((r.x1 + r.x2) / 2, r.y2, w * 0.52, std::max(2.0, h * 0.18), al_map_rgba(0, 0, 0, 60));
		// 正極凸點
		al_draw_filled_rectangle(body_x2 - 1, r.y1 + h * 0.3, r.x2, r.y2 - h * 0.3, al_map_rgb(190, 190, 195));
		al_draw_rectangle(body_x2 - 1, r.y1 + h * 0.3, r.x2, r.y2 - h * 0.3, dark, 1);
		// 銀色正極段 + 藍色身體
		al_draw_filled_rounded_rectangle(r.x1, r.y1, body_x2, r.y2, rad, rad, al_map_rgb(205, 205, 210));
		al_draw_filled_rounded_rectangle(r.x1, r.y1, cap_x1, r.y2, rad, rad, al_map_rgb(40, 70, 160));
		al_draw_filled_rectangle(cap_x1 - rad, r.y1, cap_x1, r.y2, al_map_rgb(40, 70, 160));
		// 圓柱的亮面（上面一條淡色）和暗面（下面一條深色）
		al_draw_line(r.x1 + rad, r.y1 + h * 0.22, body_x2 - rad, r.y1 + h * 0.22, al_map_rgba(255, 255, 255, 110), std::max(1.0, h * 0.12));
		al_draw_line(r.x1 + rad, r.y2 - h * 0.18, body_x2 - rad, r.y2 - h * 0.18, al_map_rgba(0, 0, 0, 70), std::max(1.0, h * 0.14));
		al_draw_rounded_rectangle(r.x1, r.y1, body_x2, r.y2, rad, rad, dark, std::max(1.0, h * 0.06));
		al_draw_line(cap_x1, r.y1, cap_x1, r.y2, dark, 1);
		// 「+」記號
		if(h >= 10) {
			const double px = cap_x1 - w * 0.09, py = (r.y1 + r.y2) / 2, s = h * 0.2;
			al_draw_line(px - s, py, px + s, py, al_map_rgb(240, 240, 240), std::max(1.0, h * 0.08));
			al_draw_line(px, py - s, px, py + s, al_map_rgb(240, 240, 240), std::max(1.0, h * 0.08));
		}
	}
};

static void
draw_drawer_battery(const Rectangle &r) { BatteryItem::draw_battery(r, true); }

// ---------------------------------------------------------------------------
// 隔間門（隔間一、二之間）：要先點一下打開，再點一下才走過去；門往隔間一（第 1~4 面）那邊打開（使用者 2026-12-16 要求）
// ---------------------------------------------------------------------------

// 門框的顏色：鏡子色的門用和鏡子一樣的外框，其他顏色用同色系深一點
static ALLEGRO_COLOR
door_edge_color(ALLEGRO_COLOR c) {
	unsigned char r, g, b;
	al_unmap_rgb(c, &r, &g, &b);
	if(r == 0xEC && g == 0xFF && b == 0xFF) return al_map_rgb(150, 190, 190);
	return al_map_rgb(r * 7 / 10, g * 7 / 10, b * 7 / 10);
}

// 打開後的門口：看到另一個房間（淺灰色的牆，下面一條地板），q 是門口的 4 個角（左上、右上、右下、左下）
static void
draw_doorway(const Point q[4], ALLEGRO_COLOR edge) {
	auto lerp = [](const Point &a, const Point &b, double k) { return Point(a.x + (b.x - a.x) * k, a.y + (b.y - a.y) * k); };
	const Point fl = lerp(q[0], q[3], 0.86), fr = lerp(q[1], q[2], 0.86); // 地板線
	draw_face(q[0], q[1], fr, fl, al_map_rgb(238, 238, 238), edge, 0, 0);
	draw_face(fl, fr, q[2], q[3], al_map_rgb(205, 205, 205), edge, 0, 0);
	draw_face(q[0], q[1], q[2], q[3], al_map_rgba(0, 0, 0, 0), edge, 0, 4);
}

// 門板（四邊形 p0 p1 p2 p3：鉸鏈那邊上、外側上、外側下、鉸鏈那邊下），外側邊上畫一個門把
static void
draw_door_panel(const Point &p0, const Point &p1, const Point &p2, const Point &p3, ALLEGRO_COLOR color) {
	const ALLEGRO_COLOR edge = door_edge_color(color);
	draw_face(p0, p1, p2, p3, color, edge, 0, 3);
	const double k = 0.85; // 門把在門板寬度 85% 的地方、高度一半
	const Point top(p0.x + (p1.x - p0.x) * k, p0.y + (p1.y - p0.y) * k), bot(p3.x + (p2.x - p3.x) * k, p3.y + (p2.y - p3.y) * k);
	al_draw_filled_circle((top.x + bot.x) / 2, (top.y + bot.y) / 2, std::max(2.0, std::abs(p1.x - p0.x) * 0.05), edge);
}

// 第 3 面隔間門上的鎖孔：門把那一邊（鉸鏈在左，所以在右邊 85% 的地方）、門高一半，金色圓形鎖蓋 + 黑色鑰匙孔
static void
draw_keyhole_at(float cx, float cy, float r) {
	al_draw_filled_circle(cx, cy, r, al_map_rgb(205, 170, 70));
	al_draw_circle(cx, cy, r, al_map_rgb(130, 100, 35), 1.5);
	const ALLEGRO_COLOR black = al_map_rgb(25, 20, 15);
	al_draw_filled_circle(cx, cy - r * 0.2, r * 0.28, black);
	al_draw_filled_triangle(cx, cy - r * 0.25, cx - r * 0.22, cy + r * 0.6, cx + r * 0.22, cy + r * 0.6, black);
}
static Point
door_keyhole_center(const Rectangle &a, float &r) {
	const double w = a.x2 - a.x1, h = a.y2 - a.y1;
	r = std::max(6.0, w * 0.06);
	return Point(a.x1 + w * 0.85, a.y1 + h * 0.5);
}
static void
draw_door_keyhole(const Rectangle &a) {
	float r;
	const Point c = door_keyhole_center(a, r);
	draw_keyhole_at(c.x, c.y, r);
}

// 雷射箱裡的卡片（使用者 2026-12-17，取代感應磁扣）：物品欄畫正面
static std::unique_ptr<PickupItem>
make_key_card_item() {
	return make_simple_item(ItemId::key_card, "Card", al_map_rgb(200, 200, 205), [](const Rectangle &r) {
		const double w = (r.x2 - r.x1) * 0.85;
		draw_key_card(icon_box(r, w, w / 1.6), false);
	});
}

// 卡片的特寫：放大畫卡片，點卡片翻面（正面 No. 黑團、背面 15），點卡片外面關掉
class KeyCardCloseup : public Closeup
{
public:
	void on_open() override { back = false; }
	bool on_click(const Point &m) override {
		if(!card.overlap(Rectangle(m.x, m.y, m.x, m.y))) return true;
		back = !back;
		return false;
	}
protected:
	void draw_content() override {
		const Rectangle &p = panel();
		const double pw = p.x2 - p.x1, ph = p.y2 - p.y1;
		double w = pw * 0.7, h = w / 1.6;
		if(h > ph * 0.7) { h = ph * 0.7; w = h * 1.6; }
		const double cx = (p.x1 + p.x2) / 2, cy = (p.y1 + p.y2) / 2 - ph * 0.04;
		card = Rectangle(cx - w / 2, cy - h / 2, cx + w / 2, cy + h / 2);
		draw_key_card(card, back);
		draw_scaled_text(cx, p.y2 - ph * 0.07, ph * 0.06, al_map_rgb(120, 120, 120), "Click the card to flip it");
	}
private:
	bool back = false;
	Rectangle card;
};

// 冷氣遙控器（使用者 2026-12-18 要求）：直立的白色遙控器，上面一塊灰綠色液晶螢幕，下面一顆紅色電源鍵和兩排按鈕
// r 是遙控器本身的外框（物品欄圖示和特寫共用）
static void
draw_ac_remote_front(const Rectangle &r) {
	const float x1 = r.x1, y1 = r.y1, x2 = r.x2, y2 = r.y2, w = x2 - x1, h = y2 - y1, cx = (x1 + x2) / 2, rad = w * 0.25f;
	const float lw = std::max(1.0f, w * 0.04f);
	al_draw_filled_rounded_rectangle(x1, y1, x2, y2, rad, rad, al_map_rgb(240, 240, 238));
	al_draw_rounded_rectangle(x1, y1, x2, y2, rad, rad, al_map_rgb(110, 110, 115), lw);
	al_draw_filled_rectangle(x1 + w * 0.15f, y1 + h * 0.1f, x2 - w * 0.15f, y1 + h * 0.32f, al_map_rgb(165, 185, 160)); // 液晶
	al_draw_rectangle(x1 + w * 0.15f, y1 + h * 0.1f, x2 - w * 0.15f, y1 + h * 0.32f, al_map_rgb(90, 100, 90), lw * 0.7f);
	al_draw_filled_circle(cx, y1 + h * 0.43f, w * 0.12f, al_map_rgb(210, 50, 45)); // 電源鍵
	for(int row = 0; row < 3; ++row)
		for(int col = 0; col < 2; ++col) {
			const float bx = cx + (col == 0 ? -1 : 1) * w * 0.2f, by = y1 + h * (0.58f + row * 0.13f), br = w * 0.05f;
			al_draw_filled_rounded_rectangle(bx - w * 0.13f, by - h * 0.04f, bx + w * 0.13f, by + h * 0.04f, br, br, al_map_rgb(195, 198, 205));
		}
}

class AcRemoteItem : public PickupItem
{
public:
	AcRemoteItem() : PickupItem(ItemId::ac_remote, "" /* 不顯示名稱（使用者 2026-12-18 要求） */, al_map_rgb(235, 235, 235)) {}
	void draw_icon(const Rectangle &r) const override {
		const float cx = (r.x1 + r.x2) / 2, cy = (r.y1 + r.y2) / 2, h = (r.y2 - r.y1) * 0.78f, w = h * 0.42f;
		draw_ac_remote_front(Rectangle(cx - w / 2, cy - h / 2, cx + w / 2, cy + h / 2));
	}
	// 房間裡：直立在第 5 面上鎖櫃子右半邊裡，area 就是遙控器本身
	bool draws_itself() const override { return true; }
	void draw_in_room(const ViewManager &, const std::string &, const Rectangle &a) const override { draw_ac_remote_front(a); }
};


// 冷氣遙控器的特寫（物品欄點兩下）：點遙控器翻面；背面下半部是電池蓋，點電池蓋打開，
// 裡面躺著一顆電池，點電池撿起來（Battery 4）；點遙控器外面關掉
class AcRemoteCloseup : public Closeup
{
public:
	AcRemoteCloseup(ViewManager &vm, PickupItem *battery) : vm(vm), battery(battery) {}
	void on_open() override { back = false; }
	bool on_click(const Point &m) override {
		const Rectangle q(m.x, m.y, m.x, m.y);
		if(!remote.overlap(q)) return true;
		if(!back && power.overlap(q)) {
			// 按電源鍵：電池裝好、人在第 4 面（對著冷氣）才會開／關冷氣（使用者 2026-12-18 要求）
			// 條件不符就什麼都不顯示（使用者 2026-12-18 要求不要加 Nothing happens）
			if(!PS.remote_slot.empty() && vm.current_id() == "R1_W") {
				PS.ac_vent_open = !PS.ac_vent_open;
				if(PS.ac_vent_open && PS.ac_battery_state == 0) PS.ac_battery_state = 1; // 冷氣裡的電池要掉下來了
				if(PS.ac_vent_open) vm.show_message("The air conditioner is on."); // 遙控器只留這一句（使用者 2026-12-18 要求）
			}
			return false;
		}
		if(back && !PS.remote_cover_open && cover.overlap(q)) {
			PS.remote_cover_open = true;
			return false;
		}
		if(back && PS.remote_cover_open) {
			// 點有電池的凹槽：拿出電池放進物品欄
			if(!PS.remote_slot.empty() && slot.overlap(q)) {
				vm.inventory.add(PS.remote_slot);
				PS.remote_slot.clear();
				return false;
			}
			if(cover.overlap(q)) {
				// 點電池座的其他地方（空的凹槽、邊框）：把電池蓋蓋回去
				PS.remote_cover_open = false;
				return false;
			}
		}
		back = !back;
		return false;
	}
	// 拿著電池點空的凹槽：裝進去
	bool on_use(const Point &m, const std::string &item) override {
		const Rectangle q(m.x, m.y, m.x, m.y);
		if(!back || !PS.remote_cover_open || !ItemId::is_battery(item)) return false;
		if(PS.remote_slot.empty() && slot.overlap(q)) {
			vm.inventory.remove(item);
			PS.remote_slot = item;
			return true;
		}
		return false;
	}
protected:
	void draw_content() override {
		const Rectangle &p = panel();
		const double ph = p.y2 - p.y1, cx = (p.x1 + p.x2) / 2, cy = (p.y1 + p.y2) / 2 - ph * 0.03;
		const float h = ph * 0.8, w = h * 0.42f;
		const float x1 = cx - w / 2, y1 = cy - h / 2, x2 = cx + w / 2, y2 = cy + h / 2, rad = w * 0.25f;
		remote = Rectangle(x1, y1, x2, y2);
		power = Rectangle(cx - w * 0.15f, y1 + h * 0.43f - w * 0.15f, cx + w * 0.15f, y1 + h * 0.43f + w * 0.15f); // 正面的紅色電源鍵
		cover = Rectangle(x1 + w * 0.12f, y1 + h * 0.5f, x2 - w * 0.12f, y2 - h * 0.08f);
		if(!back) {
			draw_ac_remote_front(remote);
		} else {
			const ALLEGRO_COLOR edge = al_map_rgb(110, 110, 115);
			al_draw_filled_rounded_rectangle(x1, y1, x2, y2, rad, rad, al_map_rgb(228, 228, 226));
			al_draw_rounded_rectangle(x1, y1, x2, y2, rad, rad, edge, 3);
			if(!PS.remote_cover_open) {
				// 電池蓋：淡灰色的蓋子，上緣一個往下壓的小卡榫和幾條止滑紋
				al_draw_filled_rounded_rectangle(cover.x1, cover.y1, cover.x2, cover.y2, 6, 6, al_map_rgb(215, 215, 214));
				al_draw_rounded_rectangle(cover.x1, cover.y1, cover.x2, cover.y2, 6, 6, edge, 2);
				const float tcx = (cover.x1 + cover.x2) / 2, ty = cover.y1 + h * 0.05f;
				al_draw_filled_triangle(tcx - w * 0.08f, ty, tcx + w * 0.08f, ty, tcx, ty + h * 0.035f, al_map_rgb(150, 150, 150));
				for(int i = 0; i < 4; ++i) {
					const float ly = cover.y1 + h * (0.13f + i * 0.035f);
					al_draw_line(tcx - w * 0.2f, ly, tcx + w * 0.2f, ly, al_map_rgb(185, 185, 185), 2);
				}
			} else {
				// 打開了：深色的電池座，中間一條直的凹槽（2026-12-18 使用者要求只有一個孔）
				al_draw_filled_rectangle(cover.x1, cover.y1, cover.x2, cover.y2, al_map_rgb(55, 55, 58));
				al_draw_rectangle(cover.x1, cover.y1, cover.x2, cover.y2, edge, 2);
				const float cw = cover.x2 - cover.x1, ch = cover.y2 - cover.y1, ccx = (cover.x1 + cover.x2) / 2;
				al_draw_filled_rounded_rectangle(ccx - cw * 0.15f, cover.y1 + ch * 0.08f, ccx + cw * 0.15f, cover.y2 - ch * 0.08f, 4, 4, al_map_rgb(35, 35, 38));
				const float bw = cw * 0.24f, bl = ch * 0.8f, bx = ccx - bw / 2, by = cover.y1 + ch * 0.1f;
				slot = Rectangle(bx, by, bx + bw, by + bl);
				if(!PS.remote_slot.empty()) {
					// 電池直立：把橫躺的電池轉 90 度畫（正極朝上）
					ALLEGRO_TRANSFORM T, old;
					al_copy_transform(&old, al_get_current_transform());
					al_identity_transform(&T);
					al_rotate_transform(&T, -ALLEGRO_PI / 2);
					al_translate_transform(&T, bx + bw / 2, by + bl / 2);
					al_compose_transform(&T, &old);
					al_use_transform(&T);
					BatteryItem::draw_battery(Rectangle(-bl / 2, -bw / 2, bl / 2, bw / 2), false);
					al_use_transform(&old);
				}
			}
		}
	}
private:
	ViewManager &vm;
	PickupItem *battery;
	bool back = false;
	Rectangle remote, power, cover, slot;
};

// 剪刀（使用者 2026-12-18 要求）：第 7 面書桌右邊抽屜裡撿的，物品欄不顯示名稱，用途還沒定
static std::unique_ptr<PickupItem>
make_scissors_item() {
	return make_simple_item(ItemId::scissors, "", al_map_rgb(210, 45, 45), [](const Rectangle &r) {
		const float w = (r.x2 - r.x1) * 0.8f;
		draw_scissors(icon_box(r, w, w * 0.42f));
	});
}

// 純黑方塊（使用者 2026-12-18 要求）：魔方陣 B 格裡撿的，物品欄不顯示名稱
static std::unique_ptr<PickupItem>
make_black_cube_item() {
	return make_simple_item(ItemId::black_cube, "", al_map_rgb(0, 0, 0), [](const Rectangle &r) {
		draw_black_cube((r.x1 + r.x2) / 2, (r.y1 + r.y2) / 2, (r.x2 - r.x1) * 0.45f);
	});
}

// 第二關的長方形鏡子（使用者 2026-12-18 草圖 IMG_0217、IMG_0218）：橫的長方形，正面淡藍色框，黑色是厚度（左右薄、底下一截），
// 鏡面是鏡子色 #ECFFFF（草圖的斜線只是示意，不畫）
static void
draw_hand_mirror(float cx, float cy, float w) {
	const float h = w * 0.48f;
	const float x1 = cx - w / 2, y1 = cy - h / 2, x2 = cx + w / 2, y2 = cy + h / 2;
	const float fi = std::max(1.5f, w * 0.016f); // 淡藍框線粗細
	const ALLEGRO_COLOR blue = al_map_rgb(108, 170, 245);
	const ALLEGRO_COLOR glass = al_map_rgb(236, 255, 255);
	// 立體感（使用者 2026-12-18 草圖 IMG_0218）：黑色是鏡子的厚度，上面沒有黑邊，
	// 左右只露出薄薄一片、往下慢慢收窄，底下露出一截黑色的底面
	const float side = std::max(1.5f, w * 0.012f); // 左右黑色厚度
	const float taper = w * 0.02f;                 // 正面下緣往內收的量（上寬下窄，草圖）
	const float bottom = side * 1.5f;              // 底下黑色也只要薄薄一片（使用者 2026-12-18 要求）
	const float yb = y2 - bottom;                  // 正面（藍框）的下緣
	const ALLEGRO_COLOR dark = al_map_rgb(25, 25, 28);
	auto quad = [](float ax, float ay, float bx, float by, float cx_, float cy_, float dx, float dy, ALLEGRO_COLOR c) {
		al_draw_filled_triangle(ax, ay, bx, by, cx_, cy_, c);
		al_draw_filled_triangle(ax, ay, cx_, cy_, dx, dy, c);
	};
	// 黑色厚度：整塊上寬下窄的梯形，比正面左右各寬 side，往下多 bottom
	const float bt = taper * (1.0f + bottom / (yb - y1)); // 黑色邊沿同一條斜線延伸到最下面
	quad(x1, y1, x2, y1, x2 - bt, y2, x1 + bt, y2, dark);
	// 底面稍微亮一點，跟左右兩側分開
	quad(x1 + side + taper, yb, x2 - side - taper, yb, x2 - bt - side * 0.5f, y2 - side * 0.5f, x1 + bt + side * 0.5f, y2 - side * 0.5f, al_map_rgb(48, 48, 54));
	// 正面：淡藍框 + 鏡面，上緣貼齊最上面（上面沒有黑色）
	quad(x1 + side, y1, x2 - side, y1, x2 - side - taper, yb, x1 + side + taper, yb, blue);
	quad(x1 + side + fi, y1 + fi, x2 - side - fi, y1 + fi, x2 - side - taper - fi, yb - fi, x1 + side + taper + fi, yb - fi, glass);
	// 草圖上的斜線只是示意鏡面，不畫（使用者 2026-12-18 說）
	// 第二關：鏡子上畫的筆畫（從鏡面上緣往下長）
	draw_mirror_painted_strokes(x1 + side + fi, y1 + fi, x2 - side - fi, yb - fi);
	// 右上角一顆星星（使用者 2026-12-18 草圖 IMG_0219）：放到出口門上時要跟門上的星星對齊
	{
		const float r = w * 0.045f;
		draw_exit_star(x2 - side - taper * 0.2f - fi - r * 1.2f, y1 + fi + r * 1.2f, r);
	}
}

static std::unique_ptr<PickupItem>
make_hand_mirror_item() {
	return make_simple_item(ItemId::hand_mirror, "Mirror", al_map_rgb(236, 255, 255), [](const Rectangle &r) {
		draw_hand_mirror((r.x1 + r.x2) / 2, (r.y1 + r.y2) / 2, (r.x2 - r.x1) * 0.86f);
	});
}

// 長方形鏡子的特寫（使用者 2026-12-18 要求）：物品欄點兩下打開，把鏡子放大畫在框中間；點鏡子以外的地方關掉
class HandMirrorCloseup : public Closeup
{
public:
	bool on_click(const Point &m) override { return !mirror.overlap(Rectangle(m.x, m.y, m.x, m.y)); }
protected:
	void draw_content() override {
		const Rectangle &p = panel();
		const float pw = p.x2 - p.x1, ph = p.y2 - p.y1;
		float w = pw * 0.8f;
		if(w * 0.48f > ph * 0.75f) w = ph * 0.75f / 0.48f;
		const float cx = (p.x1 + p.x2) / 2, cy = (p.y1 + p.y2) / 2;
		mirror = Rectangle(cx - w / 2, cy - w * 0.24f, cx + w / 2, cy + w * 0.24f);
		draw_hand_mirror(cx, cy, w);
	}
private:
	Rectangle mirror;
};

// 隔間一東北角層架上的密碼櫃特寫（使用者 2026-12-18 要求）。鎖面照使用者草圖 IMG_0222：門上三個方形凹洞
// （大小跟第 1 面紅色架子上的藍色方塊一樣，往裡面凹、四邊斜面），右邊一顆星星。怎麼打開還沒定，目前點了沒反應
static void
draw_square_hole(float x1, float y1, float x2, float y2) {
	const float d = (x2 - x1) * 0.18f; // 斜面的寬
	const ALLEGRO_COLOR edge = al_map_rgb(60, 62, 66);
	al_draw_filled_rectangle(x1, y1, x2, y2, al_map_rgb(60, 62, 68));
	draw_quad({x1, y1, x2, y1, x2 - d, y1 + d, x1 + d, y1 + d}, al_map_rgb(85, 87, 93), edge, 1);   // 上斜面（暗）
	draw_quad({x1, y2, x2, y2, x2 - d, y2 - d, x1 + d, y2 - d}, al_map_rgb(150, 152, 158), edge, 1); // 下斜面（亮）
	draw_quad({x1, y1, x1 + d, y1 + d, x1 + d, y2 - d, x1, y2}, al_map_rgb(110, 112, 118), edge, 1); // 左斜面
	draw_quad({x2, y1, x2 - d, y1 + d, x2 - d, y2 - d, x2, y2}, al_map_rgb(125, 127, 133), edge, 1); // 右斜面
	al_draw_filled_rectangle(x1 + d, y1 + d, x2 - d, y2 - d, al_map_rgb(45, 47, 52));                // 洞底
	al_draw_rectangle(x1, y1, x2, y2, edge, 2);
}
// 金色鑰匙橫放：左邊圓形握柄（中間有洞）、右邊鑰匙桿和兩個齒（物品欄圖示、密碼櫃裡共用）
static void
draw_key_shape(const Rectangle &r, ALLEGRO_COLOR gold, ALLEGRO_COLOR dark) {
	const double w = (r.x2 - r.x1) * 0.72, cx = (r.x1 + r.x2) / 2, cy = (r.y1 + r.y2) / 2;
	const float x1 = cx - w / 2, x2 = cx + w / 2, ring = w * 0.17;
	const float rcx = x1 + ring, sh = w * 0.06; // 握柄中心、桿子的半粗
	const float lw = std::max(1.0, w * 0.012);
	al_draw_filled_rectangle(rcx, cy - sh, x2, cy + sh, gold);
	al_draw_filled_rectangle(x2 - w * 0.12, cy + sh, x2 - w * 0.05, cy + sh + w * 0.12, gold);
	al_draw_filled_rectangle(x2 - w * 0.28, cy + sh, x2 - w * 0.21, cy + sh + w * 0.09, gold);
	al_draw_rectangle(rcx, cy - sh, x2, cy + sh, dark, lw);
	al_draw_filled_circle(rcx, cy, ring, gold);
	al_draw_circle(rcx, cy, ring, dark, lw * 1.5f);
	al_draw_filled_circle(rcx, cy, ring * 0.4, al_map_rgb(60, 60, 60));
}

class ShelfSafeCloseup : public Closeup
{
public:
	explicit ShelfSafeCloseup(ViewManager &vm) : vm(vm) {}
	// 手上什麼都沒拿點放了方塊的洞：方塊拿回物品欄
	bool on_click(const Point &m) override {
		if(!m.overlap(body)) return true;
		if(vm.flag(GameFlag::shelf_safe_open)) {
			// 打開後裡面放著金色鑰匙（使用者 2026-12-18 要求），點了收進物品欄
			if(!vm.flag(GameFlag::safe_key_taken) && m.overlap(key_area)) {
				vm.set_flag(GameFlag::safe_key_taken);
				vm.inventory.add(ItemId::door_key);
			}
			return false;
		}
		for(int i = 0; i < 3; ++i)
			if(safe_holes[i] >= 0 && m.overlap(holes[i])) {
				vm.inventory.add(shelf_cube_id(safe_holes[i]));
				set_hole(i, -1);
				break;
			}
		return false;
	}
	// 拿著數字方塊點空的洞：方塊放進洞裡（從物品欄拿掉）。三個洞由左到右是 3、0、8 時箱子打開，
	// 10 個方塊全部放回第 1 面的架子上，架子之後不能再點（使用者 2026-12-18 要求）
	bool on_use(const Point &m, const std::string &item_id) override {
		if(vm.flag(GameFlag::shelf_safe_open) || item_id.rfind("num_cube_", 0) != 0) return false;
		for(int i = 0; i < 3; ++i) {
			if(safe_holes[i] >= 0 || !m.overlap(holes[i])) continue;
			const int digit = item_id.back() - '0'; // 先記下來：item_id 可能是物品欄裡的字串，remove 之後就不能用了
			vm.inventory.remove(item_id);
			set_hole(i, digit);
			if(safe_holes[0] == 3 && safe_holes[1] == 0 && safe_holes[2] == 8) solve();
			return true;
		}
		return false;
	}
	static int safe_holes[3]; // 每個洞放了哪個數字的方塊，-1 = 空的
protected:
	void draw_content() override {
		const Rectangle &p = panel();
		const float pw = p.x2 - p.x1, ph = p.y2 - p.y1, cx = (p.x1 + p.x2) / 2, cy = (p.y1 + p.y2) / 2 + ph * 0.03f;
		const float w = std::min(pw * 0.62f, ph * 0.9f), h = w * 0.68f;
		const float x1 = cx - w / 2, y1 = cy - h / 2, x2 = cx + w / 2, y2 = cy + h / 2;
		body = Rectangle(x1, y1 - h * 0.08f, x2, y2);
		const ALLEGRO_COLOR edge = al_map_rgb(60, 62, 66);
		// 頂面（看得到一點）
		draw_quad({x1 + w * 0.04f, y1 - h * 0.08f, x2 - w * 0.04f, y1 - h * 0.08f, x2, y1, x1, y1}, al_map_rgb(205, 207, 212), edge, 2);
		al_draw_filled_rectangle(x1, y1, x2, y2, al_map_rgb(170, 172, 178));
		al_draw_rectangle(x1, y1, x2, y2, edge, 3);
		const float m = w * 0.04f;
		if(vm.flag(GameFlag::shelf_safe_open)) {
			// 門打開了：裡面深色、後面的板子、底板（空的）；門片往右轉開
			al_draw_filled_rectangle(x1 + m, y1 + m, x2 - m, y2 - m, al_map_rgb(30, 31, 34));
			al_draw_filled_rectangle(x1 + m * 3, y1 + m * 2.2f, x2 - m * 3, y2 - m * 2.6f, al_map_rgb(85, 87, 92));
			draw_quad({x1 + m * 3, y2 - m * 2.6f, x2 - m * 3, y2 - m * 2.6f, x2 - m, y2 - m, x1 + m, y2 - m}, al_map_rgb(120, 122, 128), edge, 1);
			// 金色鑰匙平躺在底板上
			key_area = Rectangle(cx - w * 0.24f, y2 - m * 1.8f - w * 0.2f, cx + w * 0.24f, y2 - m * 1.8f);
			if(!vm.flag(GameFlag::safe_key_taken))
				draw_key_shape(key_area, al_map_rgb(215, 178, 72), al_map_rgb(130, 100, 35));
			const float ow = w * 0.2f, grow = h * 0.06f;
			draw_quad({x2 - m, y1 + m, x2 - m + ow, y1 + m - grow, x2 - m + ow, y2 - m + grow, x2 - m, y2 - m}, al_map_rgb(178, 180, 186), edge, 2);
			return;
		}
		al_draw_filled_rectangle(x1 + m, y1 + m, x2 - m, y2 - m, al_map_rgb(178, 180, 186)); // 門
		al_draw_rectangle(x1 + m, y1 + m, x2 - m, y2 - m, edge, 2);
		// 三個方形凹洞（同一個門寬比例，房間裡畫的也是這樣：每個洞寬 0.22 門寬）+ 右邊的星星
		const float hs = w * 0.22f, gap = w * 0.04f, hy1 = cy - hs / 2;
		const float hx0 = x1 + w * 0.07f;
		for(int i = 0; i < 3; ++i) {
			const float hx = hx0 + i * (hs + gap);
			holes[i] = Rectangle(hx, hy1, hx + hs, hy1 + hs);
			draw_square_hole(hx, hy1, hx + hs, hy1 + hs);
			if(safe_holes[i] >= 0) { // 洞裡放著的方塊：藍色正面 + 數字，剛好塞滿
				const float in = hs * 0.06f;
				al_draw_filled_rectangle(hx + in, hy1 + in, hx + hs - in, hy1 + hs - in, al_map_rgb(150, 200, 250));
				al_draw_rectangle(hx + in, hy1 + in, hx + hs - in, hy1 + hs - in, al_map_rgb(60, 120, 210), 2);
				const char text[2] = {static_cast<char>('0' + safe_holes[i]), 0};
				draw_scaled_text(hx + hs / 2, hy1 + hs / 2, hs * 0.6f, al_map_rgb(30, 60, 120), text);
			}
		}
		draw_exit_star(x1 + w * 0.9f, cy, w * 0.045f);
	}
private:
	void set_hole(int i, int digit) {
		safe_holes[i] = digit;
		vm.set_flag(std::string("safe_hole_") + char('0' + i), digit >= 0); // 房間裡的櫃子也畫出洞裡的方塊
	}
	void solve() {
		vm.set_flag(GameFlag::shelf_safe_open);
		for(int i = 0; i < 3; ++i) set_hole(i, -1);
		for(int k = 0; k < 10; ++k) {
			const std::string id = shelf_cube_id(shelf_cubes[k].digit);
			while(vm.inventory.has(id)) vm.inventory.remove(id);
			PS.shelf_cube_taken[k] = false;
		}
		// 架子不能再點：拿掉熱點的特寫，點擊範圍移到畫面外（滑鼠指到也不會有橘框）；熱點還留著，架子照樣畫（painter 不看範圍）
		for(Hotspot &h : vm.get_view("R1_N")->hotspots)
			if(h.id == "red_shelf") { h.zoom.clear(); h.area = Rectangle(-20, -20, -10, -10); }
	}
	ViewManager &vm;
	Rectangle body, holes[3], key_area;
};
int ShelfSafeCloseup::safe_holes[3] = {-1, -1, -1};

// 數字方塊道具（使用者 2026-12-18 要求）：第 1 面米色架子特寫裡點方塊收進物品欄，物品欄不顯示名稱
static std::unique_ptr<PickupItem>
make_num_cube_item(int digit) {
	return make_simple_item(shelf_cube_id(digit), "", al_map_rgb(150, 200, 250), [digit](const Rectangle &r) {
		draw_num_cube_icon((r.x1 + r.x2) / 2, (r.y1 + r.y2) / 2, (r.x2 - r.x1) * 0.55f, digit);
	});
}

// 第 1 面米色架子的特寫（使用者 2026-12-18 要求）：把房間裡的架子整個放大畫在框裡（用 transform 放大），
// 點方塊就收進物品欄、架子上不再畫；點架子以外的地方關掉
class NumShelfCloseup : public Closeup
{
public:
	NumShelfCloseup(ViewManager &vm, const RoomProjection &R, const Rectangle &area) : vm(vm), R(R), area(area) {}
	bool on_click(const Point &m) override {
		if(k_ <= 0) return true;
		const Point rp((m.x - ox_) / k_, (m.y - oy_) / k_); // 換回房間座標
		for(int k = 9; k >= 0; --k) { // 後畫的在上面，從後面找
			if(PS.shelf_cube_taken[k] || !rp.overlap(shelf_cube_rect(R, k))) continue;
			PS.shelf_cube_taken[k] = true;
			vm.inventory.add(shelf_cube_id(shelf_cubes[k].digit));
			return false;
		}
		return !rp.overlap(area);
	}
protected:
	void draw_content() override {
		const Rectangle &p = panel();
		const float pw = p.x2 - p.x1, ph = p.y2 - p.y1, aw = area.x2 - area.x1, ah = area.y2 - area.y1;
		k_ = std::min(pw * 0.85f / aw, ph * 0.85f / ah);
		ox_ = (p.x1 + p.x2) / 2 - (area.x1 + area.x2) / 2 * k_;
		oy_ = (p.y1 + p.y2) / 2 - (area.y1 + area.y2) / 2 * k_;
		ALLEGRO_TRANSFORM t, old;
		al_copy_transform(&old, al_get_current_transform());
		al_identity_transform(&t);
		al_scale_transform(&t, k_, k_);
		al_translate_transform(&t, ox_, oy_);
		al_compose_transform(&t, &old);
		al_use_transform(&t);
		draw_red_shelf(R);
		al_use_transform(&old);
	}
private:
	ViewManager &vm;
	RoomProjection R;
	Rectangle area;
	float k_ = 0, ox_ = 0, oy_ = 0;
};

// 鑰匙：隔間門的金色鑰匙；其他鑰匙（例如第 5 面櫃子的銀色鑰匙）用同一個樣子、不同顏色
static std::unique_ptr<PickupItem>
make_key_item(const std::string &id = ItemId::door_key, const std::string &name = "Key",
	ALLEGRO_COLOR gold = al_map_rgb(215, 178, 72), ALLEGRO_COLOR dark = al_map_rgb(130, 100, 35)) {
	return make_simple_item(id, name, gold, [gold, dark](const Rectangle &r) { draw_key_shape(r, gold, dark); });
}


static void
draw_tri_prism(const Rectangle &r) {
	// 直角稜鏡（使用者 2026-12-17 參考照片 + 草圖）：直立的三角柱（金屬鏡面），從前上方看。
	// 頂面三角形：FL（前左）、FR（前右，直角）、BR（後右）。看得到正面（FL-FR，鏡面）和右側面（FR-BR，黑底）；斜邊那面在左後方
	const float cx = (r.x1 + r.x2) / 2, cy = (r.y1 + r.y2) / 2;
	const float w = (r.x2 - r.x1) * 0.32f, H = w * 1.55f, d = w * 0.8f, sx = w * 0.16f; // 正面寬、柱高、頂面深度、右側面寬
	const float top = cy - (H + d) / 2;
	const float flx = cx - (w + sx) / 2, fly = top + d, frx = flx + w, fry = fly, brx = frx + sx, bry = top;
	const ALLEGRO_COLOR edge = tri_mirror_edge();
	// 右側面：黑底
	draw_quad({frx, fry, brx, bry, brx, bry + H, frx, fry + H}, al_map_rgb(22, 22, 26), edge, 1.2f);
	// 正面：金屬鏡面（使用者 2026-12-17 要求，和房間的鏡子同色），下半部暗一點
	al_draw_filled_rectangle(flx, fly, frx, fry + H, tri_mirror_face());
	al_draw_filled_rectangle(flx, fly + H * 0.6f, frx, fry + H, tri_mirror_side());
	al_draw_line(flx + w * 0.18f, fly + 3, flx + w * 0.18f, fly + H - 3, al_map_rgba(255, 255, 255, 240), 2.5f); // 白色反光
	al_draw_line(flx + w * 0.3f, fly + 5, flx + w * 0.3f, fly + H * 0.5f, al_map_rgba(255, 255, 255, 170), 1);
	al_draw_rectangle(flx, fly, frx, fry + H, edge, 1.2f);
	// 頂面：金屬的直角三角形
	al_draw_filled_triangle(flx, fly, frx, fry, brx, bry, tri_mirror_top());
	al_draw_triangle(flx, fly, frx, fry, brx, bry, edge, 1.2f);
	al_draw_line(frx, fry, frx, fry + H, al_map_rgb(240, 244, 248), 1.5f); // 前右那條稜很亮
}

/**
 * @brief 三角鏡（直角稜鏡，使用者 2026-12-17 草圖和參考照片）：畫法見 draw_tri_prism。
 * 放在第 1 面魔方陣中間那格（5）裡面，插灰色 USB 打開後在魔方陣特寫裡點來撿（使用者 2026-12-17 要求）；用途還沒定
 */
static std::unique_ptr<PickupItem>
make_tri_mirror_item(const std::string &id, const std::string &name) {
	return make_simple_item(id, name, al_map_rgb(110, 170, 240), [](const Rectangle &r) { draw_tri_prism(r); });
}
