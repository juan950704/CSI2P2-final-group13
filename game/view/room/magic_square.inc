// 第 5 面的魔方陣櫃子（USB 孔、中間 5 那格的小門和三角鏡、B 格刷卡）。
// 這個檔案只給 view/RoomSetup.cpp include（拆檔：2026-12-19，使用者要求整理程式碼），不要單獨編譯或在別的地方 include：
// 裡面用到的東西（PS、make_hotspot、RoomProjection……）都定義在 RoomSetup.cpp 或排在它前面的 .inc 裡，順序不能換。

// ---------------------------------------------------------------------------
// 第一關魔方陣櫃子：C 那格正上方的外框上有一個 USB 孔（使用者 2026-12-17 要求），
// 插上灰色 USB 後，中間那格（5）的小門往左打開（鉸鏈在左邊），裡面目前是空的
// ---------------------------------------------------------------------------
// 5 那格小門打開的樣子（使用者 2026-12-18 要求）：開大約 95 度（只比 90 度多一點），所以畫面上門板很窄；
// 上緣幾乎水平（只往上一點點），下緣照舊往下長
static constexpr float magic5_door_w = 0.11f, magic5_door_top_grow = 0.02f, magic5_door_bottom_grow = 0.14f;
static Rectangle magic5_area;        // 中間那格的範圍（build_room_views 裡設定）
static Rectangle magic_usb_hole;     // USB 孔的範圍（build_room_views 裡設定）

// 只剩一個三角鏡時畫在哪（給 draw_tri_prism 的範圍）：站在格子底板的中間
static Rectangle
tri_mirror_rect() {
	const float x1 = magic5_area.x1, x2 = magic5_area.x2, y2 = magic5_area.y2, cw = x2 - x1;
	const float R = cw * 1.15f, cx = (x1 + x2) / 2, cy = y2 - 3 - R * 0.376f; // 一樣大（跟併在一起時同高）
	return Rectangle(cx - R / 2, cy - R / 2, cx + R / 2, cy + R / 2);
}

// 兩個三角鏡併在一起（使用者 2026-12-17 擺法圖）：斜邊對斜邊拼成一根四方柱，站在 5 那格中間。
// 頂面是四邊形 FL FR BR BL，對角線 FL-BR 是兩個稜鏡的接縫；正面是鏡面，右側面是前面那個稜鏡的黑底面
static void
draw_tri_pair() {
	const float x1 = magic5_area.x1, x2 = magic5_area.x2, y2 = magic5_area.y2, c = x2 - x1;
	// 塞滿格子內部（使用者 2026-12-17 說太小）：寬、高都接近整格，後面的頂邊剛好碰到格子上緣
	const float w = c * 0.74f, ox = c * 0.16f, oy = -c * 0.1f, h = c - 3 + oy - 3; // 正面寬高、往後的偏移（右上）
	const float flx = (x1 + x2) / 2 - (w + ox) / 2, frx = flx + w, by = y2 - 3, ty = by - h;
	const ALLEGRO_COLOR edge = tri_mirror_edge();
	// 右側面：黑底
	draw_quad({frx, ty, frx + ox, ty + oy, frx + ox, by + oy, frx, by}, al_map_rgb(22, 22, 26), edge, 1.2f);
	// 正面：金屬鏡面（使用者 2026-12-17 要求），下半部暗一點
	al_draw_filled_rectangle(flx, ty, frx, by, tri_mirror_face());
	al_draw_filled_rectangle(flx, ty + h * 0.6f, frx, by, tri_mirror_side());
	al_draw_line(flx + w * 0.18f, ty + 3, flx + w * 0.18f, by - 3, al_map_rgba(255, 255, 255, 240), 2);
	al_draw_rectangle(flx, ty, frx, by, edge, 1.2f);
	// 頂面：四邊形（金屬），中間一條斜的接縫
	draw_quad({flx, ty, frx, ty, frx + ox, ty + oy, flx + ox, ty + oy}, tri_mirror_top(), edge, 1.2f);
	al_draw_line(flx, ty, frx + ox, ty + oy, edge, 1.2f);
	al_draw_line(frx, ty, frx, by, al_map_rgb(240, 244, 248), 1.5f); // 前右那條稜很亮
}

// USB 孔（hole = 孔的範圍）：沒插時畫灰色外框、深色的洞和白色舌片；插上時畫灰色 USB 的尾巴蓋在孔上
static void
draw_magic_usb_hole(const Rectangle &hole) {
	const float ux1 = hole.x1, uy1 = hole.y1, ux2 = hole.x2, uy2 = hole.y2;
	al_draw_filled_rectangle(ux1 - 1.5f, uy1 - 1.5f, ux2 + 1.5f, uy2 + 1.5f, al_map_rgb(150, 150, 155));
	al_draw_filled_rectangle(ux1, uy1, ux2, uy2, al_map_rgb(35, 35, 38));
	al_draw_filled_rectangle(ux1 + 2, uy1 + 1, ux2 - 2, uy1 + (uy2 - uy1) * 0.45f, al_map_rgb(235, 235, 238));
	al_draw_rectangle(ux1 - 1.5f, uy1 - 1.5f, ux2 + 1.5f, uy2 + 1.5f, al_map_rgb(80, 80, 85), 1);
	if(PS.magic_usb_in) {
		// 插著的灰色 USB：從正面看是比孔大一點的灰色塊（USB 的屁股朝玩家）
		al_draw_filled_rounded_rectangle(ux1 - 3, uy1 - 3, ux2 + 3, uy2 + 3, 2, 2, al_map_rgb(200, 200, 205));
		al_draw_rounded_rectangle(ux1 - 3, uy1 - 3, ux2 + 3, uy2 + 3, 2, 2, al_map_rgb(110, 110, 118), 1.2f);
		al_draw_line(ux1, (uy1 + uy2) / 2, ux2, (uy1 + uy2) / 2, al_map_rgb(150, 150, 158), 1);
	}
}

// 中間那格打開了：格子變成深色的空洞（有內側板），小門以左邊為軸往玩家、往左轉開（畫成左邊一片斜的窄門板）
static void
draw_magic5_open(const Rectangle &) {
	if(!PS.magic5_open) return;
	const float x1 = magic5_area.x1, y1 = magic5_area.y1, x2 = magic5_area.x2, y2 = magic5_area.y2;
	const ALLEGRO_COLOR edge = al_map_rgb(90, 90, 96);
	al_draw_filled_rectangle(x1, y1, x2, y2, al_map_rgb(40, 40, 44));
	const float bi = 10; // 裡面往後縮
	al_draw_filled_rectangle(x1 + bi, y1 + bi * 0.6f, x2 - bi, y2 - bi, al_map_rgb(70, 70, 76));                          // 後板
	draw_quad({x1 + bi, y2 - bi, x2 - bi, y2 - bi, x2, y2, x1, y2}, al_map_rgb(110, 110, 116), edge, 1);                 // 底板
	draw_quad({x2 - bi, y1 + bi * 0.6f, x2, y1, x2, y2, x2 - bi, y2 - bi}, al_map_rgb(55, 55, 60), edge, 1);            // 右側板
	al_draw_rectangle(x1, y1, x2, y2, edge, 1.5f);
	if(!PS.tri_taken[0] && !PS.tri_taken[1]) draw_tri_pair();                     // 兩個三角鏡斜邊靠斜邊併成一根方柱（使用者 2026-12-17 擺法圖）
	else if(!PS.tri_taken[0] || !PS.tri_taken[1]) draw_tri_prism(tri_mirror_rect()); // 只剩一個：單獨站在中間
	// 小門：鉸鏈在左邊（x1），另一邊轉到左邊、靠近玩家所以高一點
	const float open_w = (x2 - x1) * magic5_door_w, grow_t = (y2 - y1) * magic5_door_top_grow, grow = (y2 - y1) * magic5_door_bottom_grow;
	draw_quad({x1, y1, x1 - open_w, y1 - grow_t, x1 - open_w, y2 + grow, x1, y2}, al_map_rgb(24, 24, 28), edge, 1.5f); // 門背面黑色（使用者 2026-12-17 要求）
	draw_quad({x1 - open_w - 3, y1 - grow_t + 1, x1 - open_w, y1 - grow_t, x1 - open_w, y2 + grow, x1 - open_w - 3, y2 + grow - 1},
		al_map_rgb(150, 150, 156), edge, 0.8f); // 門的厚度
	if(PS.door5_mirror.empty()) return;
	// 三角鏡貼在門背面（使用者 2026-12-17 要求 + 草圖 IMG_0206）：鏡子的黑色正方形面 = 整片門背面，
	// 頂面直角三角形的直角在門軸（x1, y1），另一條直角邊沿著格子上緣往右伸到格子右邊（A），
	// 斜邊那面（金屬鏡面）從門外緣（F）斜到 A、朝玩家；整個鏡子塞進 5 那格裡
	const float fx = x1 - open_w, fty = y1 - grow_t, fby = y2 + grow;
	const float ax = x2 - 10, aty = y1 + 3, aby = y2 - 6; // A 在格子後面右邊，比較遠所以短一點
	// 鏡面的左邊從門外緣（F）開始，把整片黑色門背面蓋住（鏡子的黑色面貼齊門背面，使用者 2026-12-17 指正），
	// 往右後方斜到格子右邊（A，比較遠所以短一點），右邊露出一點格子裡面
	const ALLEGRO_COLOR gedge = tri_mirror_edge();
	draw_quad({fx, fty, ax, aty, ax, aby, fx, fby}, tri_mirror_face(), gedge, 1.5f);
	al_draw_line(fx + (ax - fx) * 0.22f, fty + (aty - fty) * 0.22f + 4, fx + (ax - fx) * 0.22f, fby + (aby - fby) * 0.22f - 4,
		al_map_rgba(255, 255, 255, 220), 2.5f); // 反光
}

// B 格（右下角）感應卡片打開（使用者 2026-12-18 草圖）：拿卡片點特寫裡的 B 格，卡片直立貼在 B 格上（下半截超出櫃子）停 1 秒，然後 B 格的小門打開，裡面目前是空的
static Rectangle magicB_area;           // B 格的範圍（build_room_views 裡設定）
static constexpr double magicB_swipe_time = 1.0; // 卡片貼著幾秒
static bool magicB_is_open() { return PS.magicB_swipe_start >= 0 && al_get_time() - PS.magicB_swipe_start >= magicB_swipe_time; }

// 純黑方塊（B 格裡、物品欄圖示共用）：扁平的方片（使用者 2026-12-18 指正不是正方體），正面是邊長 s 的正方形，
// 厚度很薄，只看得到一條窄窄的頂面和右側面。中心 (cx, cy)，全黑只有邊線是深灰
static void
draw_black_cube(float cx, float cy, float s) {
	const float o = s * 0.08f, x1 = cx - (s + o) / 2, y2 = cy + (s + o) / 2, x2 = x1 + s, y1 = y2 - s;
	const ALLEGRO_COLOR edge = al_map_rgb(60, 60, 64);
	draw_quad({x1, y1, x2, y1, x2 + o, y1 - o, x1 + o, y1 - o}, al_map_rgb(14, 14, 16), edge, 1);
	draw_quad({x2, y1, x2 + o, y1 - o, x2 + o, y2 - o, x2, y2}, al_map_rgb(6, 6, 8), edge, 1);
	al_draw_filled_rectangle(x1, y1, x2, y2, al_map_rgb(0, 0, 0));
	al_draw_rectangle(x1, y1, x2, y2, edge, 1);
}

static void
draw_magicB(const Rectangle &) {
	if(PS.magicB_swipe_start < 0) return;
	const float x1 = magicB_area.x1, y1 = magicB_area.y1, x2 = magicB_area.x2, y2 = magicB_area.y2, c = x2 - x1;
	const double t = (al_get_time() - PS.magicB_swipe_start) / magicB_swipe_time;
	if(t < 1) {
		// 卡片貼著：直立的卡片蓋在 B 格上，上緣在格子上緣下面一點，下半截超出櫃子（照草圖）。
		// 卡片本來是橫的，轉 90 度畫
		const float cw = c * 0.85f, ch = cw * 1.6f; // 直立後的寬、高
		const float cx = (x1 + x2) / 2, top = y1 + c * 0.1f, cy = top + ch / 2;
		ALLEGRO_TRANSFORM T, old;
		al_copy_transform(&old, al_get_current_transform());
		al_identity_transform(&T);
		al_rotate_transform(&T, ALLEGRO_PI / 2);
		al_translate_transform(&T, cx, cy);
		al_compose_transform(&T, &old);
		al_use_transform(&T);
		draw_key_card(Rectangle(-ch / 2, -cw / 2, ch / 2, cw / 2), false);
		al_use_transform(&old);
		return;
	}
	// 打開：格子變深色的空洞，小門以左邊為軸往玩家、往左轉開（使用者 2026-12-18 改成開在左邊），
	// 裡面的底板中間放一個純黑方塊（撿走後是空的）
	const ALLEGRO_COLOR edge = al_map_rgb(90, 90, 96);
	al_draw_filled_rectangle(x1, y1, x2, y2, al_map_rgb(40, 40, 44));
	const float bi = 10;
	al_draw_filled_rectangle(x1 + bi, y1 + bi * 0.6f, x2 - bi, y2 - bi, al_map_rgb(70, 70, 76));                // 後板
	draw_quad({x1 + bi, y2 - bi, x2 - bi, y2 - bi, x2, y2, x1, y2}, al_map_rgb(110, 110, 116), edge, 1);       // 底板
	draw_quad({x1, y1, x1 + bi, y1 + bi * 0.6f, x1 + bi, y2 - bi, x1, y2}, al_map_rgb(55, 55, 60), edge, 1);  // 左側板
	al_draw_rectangle(x1, y1, x2, y2, edge, 1.5f);
	if(!PS.magicB_cube_taken) {
		// 照使用者 2026-12-18 草圖：方塊很大，幾乎塞滿格子
		const float s = c * 0.6f;
		draw_black_cube((x1 + x2) / 2 + c * 0.02f, y2 - bi * 0.4f - s * 0.65f, s);
	}
	// 門：鉸鏈在格子左邊，開大約 95 度，寬度和 5 那格的門一樣（使用者 2026-12-18 要求）。
	// B 格在視線中心的下方，外緣靠近玩家所以上下緣都往下斜：5 那格的門上緣在視線高度幾乎水平、下緣往下 0.14 格，
	// 照同樣的透視比例，B 格低一格，上緣往下約 0.14 格、下緣往下約 0.28 格
	const float h = y2 - y1, ow = c * magic5_door_w, top_drop = h * 0.14f, bot_drop = h * 0.28f;
	// 樣式跟 5 那格的門一樣（使用者 2026-12-18 要求）：門背面黑色，外緣一條灰色的門厚度
	draw_quad({x1, y1, x1 - ow, y1 + top_drop, x1 - ow, y2 + bot_drop, x1, y2}, al_map_rgb(24, 24, 28), edge, 1.5f);
	draw_quad({x1 - ow - 3, y1 + top_drop + 1, x1 - ow, y1 + top_drop, x1 - ow, y2 + bot_drop, x1 - ow - 3, y2 + bot_drop - 1},
		al_map_rgb(150, 150, 156), edge, 0.8f);
}

// 藍色雷射開著時選 pattern（使用者 2026-12-17）：門背面貼了三角鏡 → blue_2（反射往南，藍燈亮）；
// 5 那格的門開了但還沒貼 → blue_3（光被開著的門擋住，停在門上）；門還關著 → blue_1
static void
update_blue_pattern(ViewManager &vm) {
	if(!vm.laser_on("blue_1") && !vm.laser_on("blue_2") && !vm.laser_on("blue_3")) return;
	const char *want = !PS.door5_mirror.empty() ? "blue_2" : (PS.magic5_open ? "blue_3" : "blue_1");
	for(const char *id : {"blue_1", "blue_2", "blue_3"}) vm.set_laser(id, std::string(id) == want);
	PS.laser_box_lit[0] = !PS.door5_mirror.empty();
}

// 拿著三角鏡點 5 那格打開的門背面（黑色）：鏡子從物品欄拿掉，黑色面自動貼齊門背面（使用者 2026-12-17 要求）
static bool
try_door5_mirror(ViewManager &vm, const std::string &item) {
	if(!PS.magic5_open || !PS.door5_mirror.empty() || (item != ItemId::tri_mirror1 && item != ItemId::tri_mirror2)) return false;
	vm.inventory.remove(item);
	PS.door5_mirror = item;
	update_blue_pattern(vm); // 藍色雷射開著的話換成被鏡子反射的 blue_2，第 3 面雷射箱的藍燈亮
	check_laser_box(vm);
	return true;
}

// 拿著灰色 USB 插進孔：插上、USB 從物品欄拿掉，中間那格打開
static bool
try_magic_usb(ViewManager &vm, const std::string &item) {
	if(item != ItemId::usb_gray || PS.magic_usb_in) return false;
	vm.inventory.remove(item);
	PS.magic_usb_in = true;
	PS.magic5_open = true;
	View *v = vm.get_view("R1_N");
	for(Hotspot &h : v->hotspots)
		if(h.id == "magic_4") h.text.clear(); // 打開後格子上不再寫 5
	update_blue_pattern(vm); // 藍色雷射開著的話被打開的門擋住（blue_3）
	return true;
}

// 魔方陣的特寫：跟原本一樣把群組放大，另外可以在特寫裡拿 USB 點孔
class MagicCloseup : public HotspotGroupCloseup
{
public:
	MagicCloseup(ViewManager &vm, const Rectangle &hole) : HotspotGroupCloseup(vm, "R1_N", "magic"), vm_(vm), hole(hole) {}
	bool on_use(const Point &m, const std::string &item_id) override {
		const Point q = vm_.hotspot_group_to_scene("R1_N", "magic", panel(), m);
		const Rectangle near(hole.x1 - 6, hole.y1 - 6, hole.x2 + 6, hole.y2 + 6);
		if(q.overlap(near)) return try_magic_usb(vm_, item_id);
		// 拿卡片點 B 格：開始刷卡，卡片從物品欄拿掉
		if(item_id == ItemId::key_card && PS.magicB_swipe_start < 0 && q.overlap(magicB_area)) {
			PS.magicB_swipe_start = al_get_time();
			vm_.inventory.remove(item_id); // 刷完卡片就不見了（使用者 2026-12-18 要求），貼著的那 1 秒還畫在 B 格上
			for(Hotspot &h : vm_.get_view("R1_N")->hotspots)
				if(h.id == "magic_8") h.text.clear(); // 打開後格子上不再寫 B（字會畫在最上面，所以要清掉）
			return true;
		}
		// 門背面（往左翻開的那片）或 5 那格：貼三角鏡
		const float ow = (magic5_area.x2 - magic5_area.x1) * magic5_door_w; // 同 draw_magic5_open
		const Rectangle door(magic5_area.x1 - ow - 6, magic5_area.y1 - 8, magic5_area.x2, magic5_area.y2 + 8);
		return q.overlap(door) && try_door5_mirror(vm_, item_id);
	}
	// 5 那格打開後，點格子裡面就把兩個三角鏡一起撿進物品欄；其他地方點一下關掉特寫
	bool on_click(const Point &m) override {
		const Point q = vm_.hotspot_group_to_scene("R1_N", "magic", panel(), m);
		// B 格打開了：點格子裡面把純黑方塊撿進物品欄
		if(magicB_is_open() && !PS.magicB_cube_taken && q.overlap(magicB_area)) {
			PS.magicB_cube_taken = true;
			vm_.inventory.add(ItemId::black_cube);
			return false;
		}
		if(!PS.magic5_open || !q.overlap(magic5_area) || (PS.tri_taken[0] && PS.tri_taken[1])) return true;
		// 點一次兩個一起拿，分開放進物品欄兩格（使用者 2026-12-17 要求）
		PS.tri_taken[0] = PS.tri_taken[1] = true;
		vm_.inventory.add(ItemId::tri_mirror1);
		vm_.inventory.add(ItemId::tri_mirror2);
		return false;
	}
private:
	ViewManager &vm_;
	Rectangle hole;
};

class DoorLightCloseup : public Closeup
{
public:
	explicit DoorLightCloseup(ViewManager &vm) : vm(vm) {}
	// 點左上角翹起來的地方：把海報撕下來（特寫不關，看得到底下的鏡子）；點其他地方關掉
	bool on_click(const Point &m) override {
		if(!vm.flag(GameFlag::poster_peeled) && m.overlap(corner_rect)) { peel_door_poster(vm); return false; }
		return true;
	}
protected:
	void draw_content() override {
		const Rectangle &p = panel();
		const double ph = p.y2 - p.y1, cx = (p.x1 + p.x2) / 2;
		const double dh = ph * 0.86, dw = dh * 0.42; // 門的比例跟房間裡的門差不多（寬 160、高約 395）
		const double y1 = p.y1 + (ph - dh) / 2;
		const Quad d{Point(cx - dw / 2, y1), Point(cx + dw / 2, y1), Point(cx + dw / 2, y1 + dh), Point(cx - dw / 2, y1 + dh)};
		draw_face(d[0], d[1], d[2], d[3], door_back_color(), door_edge_color(door_back_color()), 0, 6);
		draw_door_light(d, 6, false, vm.flag(GameFlag::poster_peeled), true);
		corner_rect = poster_corner_rect(d);
	}
private:
	ViewManager &vm;
	Rectangle corner_rect;
};
