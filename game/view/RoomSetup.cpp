#include "ViewManager.h"
#include "../data/DataCenter.h"
#include "../data/FontCenter.h"
#include "../data/ImageCenter.h"
#include <array>
#include <cmath>
#include <allegro5/allegro_font.h>
#include <memory>
#include <algorithm>
#include <functional>
#include <map>
#include <string>
#include <allegro5/allegro.h>
#include <allegro5/allegro_primitives.h>

/**
 * @file RoomSetup.cpp
 * @brief 所有房間的視角和熱點都在這裡設定。
 * @details
 * - 主要視角的 id 格式：<隔間>_<方位>，例如 R1_N（隔間一朝北）。
 * - 特寫視角的 id 格式：<所在視角>_<物件>，例如 R1_N_box1。
 * - 熱點座標是視窗座標，但右邊 220 是右側欄，場景範圍是 x 0 ~ 1060、y 0 ~ 720；正面牆的範圍用 VM.front_wall() 查。換上真正的背景圖後，按 F1 打開除錯模式，
 *   看滑鼠座標來調整每個熱點的範圍。
 * - 背景圖：設定 VM.get_view("R1_N")->image_path = "./assets/image/room/R1_N.png"; 即可，
 *   圖會自動縮放成整個視窗大小。
 *
 * 目前還沒放任何物件，每面牆只顯示一個編號 1 ~ 8，方便測試視角切換：
 *   隔間一：北 1、東 2、南 3、西 4
 *   隔間二：北 5、東 6、南 7、西 8
 *
 * 加物件的寫法（範例）：
 *   VM.add_closeup("R1_N_box1", "Box 1", "R1_N", closeup_color);
 *   VM.add_hotspot("R1_N", make_hotspot(300, 300, 500, 450, "Box 1", "R1_N_box1"));
 */

/**
 * @brief 整個遊戲的關卡進度（每個機關開了沒、道具撿走了沒、哪個插槽裝了什麼）。
 * @details 原本是散在檔案各處的 41 個 static 全域變數，2026-12-19 集中到這裡（使用者要求整理程式碼）。
 * 要重新開始一局只要 PS = PuzzleState{}，所有欄位都回到下面寫的初始值，不會漏掉哪一個。
 * 這裡只放「玩的過程中會變」的狀態；版面位置（magic5_area 之類，build_room_views 裡算的）不放這裡。
 */
struct PuzzleState {
	// ---- 隔間一 ----
	// 第 1 面：架子上的數字方塊
	bool shelf_cube_taken[10] = {};         // 架子特寫裡點了就收進物品欄
	// 第 3 面：抽屜櫃（0 紅、1 藍、2 綠），拿對應顏色的 USB 點抽屜就打開；藍色抽屜裡有一顆電池
	bool drawer_open[3] = {false, false, false};
	bool drawer_battery_taken = false;
	// 第 3 面：四位數密碼箱，裡面放一面鏡子
	int lock_digits[4] = {0, 0, 0, 0};
	bool lock_open = false;
	bool lock_mirror_taken = false;
	// 第 4 面：冷氣。遙控器兩顆電池都裝好、按電源鍵冷氣就開，出風口打開
	bool ac_vent_open = false;
	// 冷氣裡藏的電池：0 = 還在冷氣裡；1 = 冷氣開了、等特寫關掉再開始掉；2 = 正在掉（ac_battery_fall_start 起算）；
	// 3 = 躺在泰迪熊頭上；4 = 撿走了
	int ac_battery_state = 0;
	double ac_battery_fall_start = 0;
	// 第 4 面：泰迪熊。用剪刀剪開了沒（眼睛變叉叉、肚子跑出棉花）、掉出來的藍色 USB 撿走了沒
	bool teddy_cut = false, teddy_usb_taken = false;
	// 遙控器：背面電池蓋打開了沒、電池凹槽裝了哪顆電池（空字串 = 空的）
	bool remote_cover_open = false;
	std::string remote_slot = "";
	// 第 4 面：出口門。黑方片吸上去了沒、門打開了沒、長方形鏡子平放在門上了沒
	bool exit_piece_on = false;
	bool exit_door_open = false;
	bool exit_mirror_on = false;

	// ---- 隔間二 ----
	// 第 5 面：873 電子數字密碼箱（三個七段數字，每一段點了亮暗切換），裡面的內門、灰色 USB
	int box_segs[3] = {0, 0, 0};
	bool box_open = false;
	bool box_inner_open = false;            // 箱子打開後，裡面那扇有把手的內門開了沒（開了露出後面的鏡子）
	bool box_usb_taken = false;
	// 第 5 面：櫃子的兩扇門（插入鑰匙後右門彈開，再點左門左門才開）
	bool cabinet5_right_open = false;
	bool cabinet5_left_open = false;
	// 第 5 面：魔方陣櫃子。灰色 USB 插上了沒、中間那格（5）開了沒、貼在 5 那格門背面的三角鏡、
	// 5 那格裡的兩個三角鏡撿走了沒
	bool magic_usb_in = false;
	bool magic5_open = false;
	std::string door5_mirror;               // 空字串 = 還沒貼
	bool tri_taken[2] = {false, false};
	// 第 5 面：魔方陣 B 格，感應卡片貼 1 秒後打開，裡面有純黑方塊
	double magicB_swipe_start = -1;         // 開始刷卡的時間（al_get_time），-1 = 還沒刷
	bool magicB_cube_taken = false;
	// 第 6 面：雷射箱。頂面藍、紅、綠三顆燈亮了沒，三顆都亮就打開，裡面的感應卡片
	bool laser_box_lit[3] = {false, false, false};
	bool laser_box_open = false;
	bool key_card_taken = false;
	// 雷射電池座裡裝的是哪一顆電池（拆下來時還給物品欄）：第一顆魔方一格、第二顆魔方左右兩格
	std::string holder1_battery, holder2_battery[2];
	// 第 7 面：下層置物板上的藍色貼紙貼了哪個三角鏡（空字串 = 還沒貼）
	std::string pad7_mirror;
	// 第 7 面：書桌的兩個抽屜（0 左、1 右），右邊抽屜裡的剪刀
	bool study_drawer_open[2] = {false, false};
	bool scissors_taken = false;
	// 第 8 面：電腦桌。綠色 USB 撿走了沒、點過滑鼠螢幕亮了沒、數字鍵盤插到電腦上了沒
	bool green_usb_taken = false;
	bool desk_screen_awake = false;
	bool keypad_plugged = false;
};
static PuzzleState PS;

static Hotspot
make_hotspot(int x1, int y1, int x2, int y2, const std::string &label, const std::string &target) {
	Hotspot h;
	h.area = Rectangle(x1, y1, x2, y2);
	h.label = label;
	h.target = target;
	return h;
}

// ---- 以下按順序 include 拆出去的各段（後面的檔案會用到前面檔案裡的東西，順序不能換）----
#include "room/decor.inc" // 第 4 面的冷氣、泰迪熊，和牆上的各種裝飾（鏡子、畫框、空畫框）的畫法
#include "room/furniture.inc" // 房間裡的立體家具：投影用的 RoomProjection、沙發、層架、電腦桌、書桌、873 密碼箱、雷射箱、置物板、櫃子、抽屜櫃
#include "room/drawer_lockbox_desk.inc" // 第 3 面抽屜櫃（元素卡片、紅色抽屜裡的 7698 密碼箱）和抽屜櫃、數字箱、數字鍵盤、電腦桌的特寫
#include "room/items.inc" // 可以撿的道具（USB、電池、感應磁扣、遙控器、剪刀、手鏡、數字方塊、鑰匙、三角鏡）和它們的特寫，以及隔間門、層架保險箱的畫法
#include "room/door_poster.inc" // 隔間門背面的光的三原色圖、數字鍵盤和元素卡片道具
#include "room/magic_square.inc" // 第 5 面的魔方陣櫃子（USB 孔、中間 5 那格的小門和三角鏡、B 格刷卡）
#include "room/exit_door.inc" // 第 4 面的出口門（星星、黑方片、308 的上半截和鏡子倒影）

/**
 * @brief 隔間門的熱點：關著時畫原本的門，拿鑰匙點門打開（門往隔間一那邊轉），打開後再點才走到 target。
 * @param shape 側牆上的門（make_side_door 給的四邊形，順序：遠的上、近的上、近的下、遠的下）；空的表示正面牆上的門（用 area）
 * @param in_room1 這扇門是不是在隔間一那面（門往隔間一打開：在隔間一看是朝玩家轉過來，在隔間二看是往後轉開）
 * 門的正面（朝隔間一）是咖啡色、背面（朝隔間二）是鏡子色並貼著三原色圖；打開後各視角看到的門板都是背面。
 */
static Hotspot
make_room_door(ViewManager &VM, Hotspot h, bool in_room1) {
	const ALLEGRO_COLOR color = h.color;
	const std::vector<float> shape = h.shape;
	h.painter = [&VM, color, shape, in_room1](const Rectangle &a) {
		const ALLEGRO_COLOR edge = door_edge_color(color);
		const Quad q = door_panel_quad(VM, in_room1, false, a, shape);
		if(!VM.flag(GameFlag::door12)) { // 關著
			draw_face(q[0], q[1], q[2], q[3], color, edge, 0, 4);
			if(in_room1 && shape.size() != 8) draw_door_keyhole(a); // 第 3 面的門上有鎖孔（使用者 2026-12-16 要求）
			if(!in_room1) draw_door_light(q, 4, false, VM.flag(GameFlag::poster_peeled)); // 第 5、6 面看到的是背面，貼著三原色圖
			return;
		}
		Point qq[4] = {q[0], q[1], q[2], q[3]};
		draw_doorway(qq, edge);
		// 打開的門板：看到的都是背面（鏡子色 + 三原色圖）（使用者 2026-12-16 要求）
		if(VM.flag(GameFlag::door12_half)) {
			// 只開 45 度（海報已經撕掉了，所以只畫門板）；隔間二看是在牆後面，裁在門口裡
			const Quad d = door_half_quad(VM, in_room1, a, shape);
			int cx, cy, cw, ch;
			al_get_clipping_rectangle(&cx, &cy, &cw, &ch);
			if(!in_room1 && shape.size() != 8) {
				const Rectangle c = door_half_clip(a);
				al_set_clipping_rectangle(static_cast<int>(c.x1), static_cast<int>(c.y1),
					static_cast<int>(c.x2 - c.x1), static_cast<int>(c.y2 - c.y1));
			}
			draw_door_panel(d[0], d[1], d[2], d[3], door_back_color());
			al_set_clipping_rectangle(cx, cy, cw, ch);
			if(!in_room1 && shape.size() != 8) draw_face(qq[0], qq[1], qq[2], qq[3], al_map_rgba(0, 0, 0, 0), edge, 0, 4); // 門框蓋在門板上面
			return;
		}
		const Quad d = door_panel_quad(VM, in_room1, true, a, shape);
		draw_door_panel(d[0], d[1], d[2], d[3], door_back_color());
		draw_door_light(d, 3, true, VM.flag(GameFlag::poster_peeled));
	};
	const std::string target = h.target;
	h.target.clear();
	h.has_color = false;
	h.shape.clear(); // 外觀由 painter 畫；點擊範圍還是 area
	// 隔間門上鎖（使用者 2026-12-16 要求）：在隔間一（第 3 面、第 2 面側邊）拿著鑰匙點門（鎖孔）就開鎖並把門打開，鑰匙從物品欄拿掉；
	// 之後再點門就走過去。不另外開特寫（使用者要求取消門的特寫）
	h.on_use = [&VM, in_room1](const std::string &item) {
		if(item != ItemId::door_key || !in_room1 || VM.flag(GameFlag::door12_unlocked)) return false;
		VM.inventory.remove(item);
		VM.set_flag(GameFlag::door12_unlocked);
		open_room_door(VM);
		return true;
	};
	h.on_click = [&VM, target]() {
		if(!VM.flag(GameFlag::door12_unlocked)) { // 鎖著：要拿鑰匙點
			VM.show_message("It's locked.");
			return;
		}
		if(!VM.flag(GameFlag::door12)) {
			open_room_door(VM);
			return;
		}
		VM.go_to(target);
	};
	return h;
}

// 點門背面打開三原色圖特寫的熱點（不畫東西）：範圍是整片門板（使用者 2026-12-17 要求點門背面哪裡都可以，不只中間的圖）；
// open：打開後的門板上的那組（一開始關掉）。隔間一那兩面打開的門板不會跟門口重疊，點門口一樣走得過去
static void
add_door_light_hotspot(ViewManager &VM, const std::string &view, bool in_room1, bool open, const Hotspot &door) {
	Hotspot h = make_hotspot(0, 0, 0, 0, "", "");
	h.area = quad_bounds(door_panel_quad(VM, in_room1, open, door.area, door.shape));
	h.invisible = true;
	h.id = open ? "door_light_open" : "door_light_closed";
	h.zoom = "door_light";
	VM.add_hotspot(view, h);
	if(open) VM.set_hotspot_enabled(view, h.id, false);
	// 隔間一那兩面：海報撕掉後點門板切換全開 / 45 度，兩個位置各一個熱點（隔間二的門板在門口裡，點門口要能走過去，所以不放）
	if(open) {
		for(int half = 0; half < 2; ++half) {
			Hotspot s = make_hotspot(0, 0, 0, 0, "", "");
			s.area = quad_bounds(half ? door_half_quad(VM, in_room1, door.area, door.shape) : door_panel_quad(VM, in_room1, true, door.area, door.shape));
			s.invisible = true;
			s.id = half ? "door_swing_half" : "door_swing_full";
			s.on_click = [&VM]() { toggle_door_half(VM); };
			VM.add_hotspot(view, s);
			VM.set_hotspot_enabled(view, s.id, false);
		}
	}
}

// 小正方形鏡子：掛在正面牆上，中心在正中間的垂直線和紅色雷射高度線（魔方雷射口的高度）交叉的地方，邊長 72（2026-12-16 使用者要求從灰線改成紅線）
// center_square()：算出這個位置（第一關魔方陣的中間格也用同一個位置和大小）。原本是 build_room_views 裡的 lambda，2026-12-19 拆函式時搬出來
static constexpr double center_square_half = 36; // 邊長 72
static Rectangle
center_square(ViewManager &VM) {
	Rectangle f = VM.front_wall();
	const double wall_h = f.y2 - f.y1;
	const double h = laser_height;                               // 紅線的高度
	const double cx = (f.x1 + f.x2) / 2, cy = f.y2 - h * wall_h;
	return Rectangle(cx - center_square_half, cy - center_square_half, cx + center_square_half, cy + center_square_half);
}
static void
square_mirror(ViewManager &VM, const std::string &view) {
	Hotspot m = make_hotspot(0, 0, 0, 0, "", "");
	m.area = center_square(VM);
	m.has_color = true;
	m.color = al_map_rgb(0xEC, 0xFF, 0xFF); // #ECFFFF，和鏡子同色
	VM.add_hotspot(view, m);
}

/**
 * @brief 隔間門（兩面各一扇，背面貼三原色圖）和第 4 面的出口門。
 * @details 從 build_room_views 拆出來的一段（2026-12-19 整理程式碼），由 build_room_views 依序呼叫，順序不能換
 * （後加的熱點蓋在先加的上面）。
 */
static void
setup_doors(ViewManager &VM) {
	// 方位（使用者的平面圖）：隔間一在右、隔間二在左，兩個隔間共用的中間那道牆 = 隔間一的南牆(3) = 隔間二的北牆(5)。
	// 兩扇門：
	//   1. 隔間門：在中間那道牆的東端，兩面各畫一扇
	//      隔間一那面淡咖啡色 #C8A27A：朝南(3)正面牆最左邊；朝東(2)時在右邊側牆
	//      隔間二那面 #ECFFFF：朝北(5)正面牆最右邊；朝東(6)時在左邊側牆
	//   2. 出口門（偽裝成鏡子，#ECFFFF）：隔間一西牆(4)的南端 -> 朝西(4)正面牆最左邊；朝南(3)時在右邊側牆
	const ALLEGRO_COLOR mirror_color = al_map_rgb(0xEC, 0xFF, 0xFF); // #ECFFFF，和鏡子同色
	const ALLEGRO_COLOR door1_color = al_map_rgb(0xC8, 0xA2, 0x7A);  // 淡咖啡色 #C8A27A
	Hotspot door1 = make_hotspot(0, 0, 0, 0, "", "R2_N");
	door1.area = VM.front_door_area(85, 245); // 高度是牆高的 2/3
	door1.has_color = true;
	door1.color = door1_color;
	const Hotspot door1_side = VM.make_side_door(false, door1_color, "R2_N");
	VM.add_hotspot("R1_S", make_room_door(VM, door1, true));
	VM.add_hotspot("R1_E", make_room_door(VM, door1_side, true));
	Hotspot door2 = make_hotspot(0, 0, 0, 0, "", "R1_S");
	door2.area = VM.front_door_area(815, 975); // 高度是牆高的 2/3
	door2.has_color = true;
	door2.color = mirror_color;
	const Hotspot door2_side = VM.make_side_door(true, mirror_color, "R1_S");
	VM.add_hotspot("R2_N", make_room_door(VM, door2, false));
	VM.add_hotspot("R2_E", make_room_door(VM, door2_side, false));
	// 門背面的三原色圖：圖寬等於門寬，圖高佔門高的比例用第 5 面正面的門算；點圖打開特寫（加在門的熱點後面，點擊優先）
	{
		ALLEGRO_BITMAP *img = ImageCenter::get_instance()->get(door_light_path);
		const double dw = door2.area.x2 - door2.area.x1, dh = door2.area.y2 - door2.area.y1;
		door_light_frac = dw * al_get_bitmap_height(img) / al_get_bitmap_width(img) / dh;
	}
	add_door_light_hotspot(VM, "R2_N", false, false, door2);
	add_door_light_hotspot(VM, "R2_E", false, false, door2_side);
	add_door_light_hotspot(VM, "R1_S", true, true, door1);
	add_door_light_hotspot(VM, "R1_E", true, true, door1_side);
	// 隔間二那邊打開的門板跟門口重疊（點門口要能走過去），所以那兩個視角打開後不放特寫熱點，圖還是畫著

	// 出口門：還沒做開門的條件，先鎖著
	Hotspot exit_door = make_hotspot(0, 0, 0, 0, "", "");
	exit_door.area = VM.front_door_area(85, 245); // 高度是牆高的 2/3
	exit_door.has_color = true;
	exit_door.color = mirror_color;
	exit_door.zoom = "exit_door"; // 點門打開特寫，可以在特寫裡把黑方片吸上去（使用者 2026-12-18 要求）
	VM.add_hotspot("R1_W", exit_door);
	VM.add_popup("exit_door", std::make_unique<ExitDoorCloseup>(VM, mirror_color));
	{
		// 吸在門上的黑方片：畫在門上面（同一個範圍，點了一樣打開特寫）
		Hotspot piece = make_hotspot(0, 0, 0, 0, "", "");
		piece.area = exit_door.area;
		piece.painter = [](const Rectangle &a) { draw_exit_door_piece(a.x1, a.y1, a.x2, a.y2); };
		piece.id = "exit_door_piece";
		piece.zoom = "exit_door";
		VM.add_hotspot("R1_W", piece);
	}
	Hotspot exit_side = VM.make_side_door(false, mirror_color, "");
	exit_side.on_click = [&VM]() { VM.show_message("It's locked."); };
	VM.add_hotspot("R1_S", exit_side);
}

/**
 * @brief 第 4 面：冷氣機、遙控器、冷氣裡掉出來的電池、泰迪熊（剪開掉出藍色 USB）。
 * @details 從 build_room_views 拆出來的一段（2026-12-19 整理程式碼），由 build_room_views 依序呼叫，順序不能換
 * （後加的熱點蓋在先加的上面）。
 */
static void
setup_face4_ac_teddy(ViewManager &VM) {
	// 第 4 面牆（R1_W）：牆的上方中間掛一台冷氣機，冷氣機正下方的地板上坐著一隻泰迪熊
	{
		const Rectangle f = VM.front_wall();
		const double cx = (f.x1 + f.x2) / 2;
		Hotspot ac = make_hotspot(0, 0, 0, 0, "", "");
		ac.area = Rectangle(cx - 125, f.y1 + 10, cx + 125, f.y1 + 80); // 下面要留空間給牆上的編號「4」
		ac.painter = draw_air_conditioner;
		ac.id = "air_conditioner";
		VM.add_hotspot("R1_W", ac);
		Hotspot bear = make_hotspot(0, 0, 0, 0, "", "");
		// 使用者 2026-12-18 要求放大 1.3 倍（原本 110 x 130），右手（畫面左邊垂下的那隻）的最下面對齊牆和地板的交界（f.y2），
		// 腳伸到地板上
		const float bw = 110 * 1.3f, bh = 130 * 1.3f, bs = std::min(bw / 360.0f, bh / 480.0f); // bs 同 teddy_scale
		const float bear_y2 = (float)f.y2 + (teddy_ref_bottom - teddy_ref_hand_bottom) * bs;
		bear.area = Rectangle(cx - bw / 2, bear_y2 - bh, cx + bw / 2, bear_y2);
		bear.painter = draw_teddy_bear;
		bear.id = "teddy_bear";
		// 拿剪刀點泰迪熊（使用者 2026-12-18 要求）：眼睛變叉叉、肚子跑出一團棉花，藍色 USB 掉在熊右邊的地上；剪刀留在物品欄
		bear.on_use = [&VM](const std::string &item) {
			if(item != ItemId::scissors || PS.teddy_cut) return false;
			PS.teddy_cut = true;
			VM.set_hotspot_enabled("R1_W", "teddy_usb", true);
			return true;
		};
		VM.add_hotspot("R1_W", bear);
		{ // 掉在熊右邊地上的藍色 USB：點了撿起來
			const float us = 40, ux = cx + 112 * bs, uy = bear_y2 - us + 2; // 熊腳的右邊（腳最右邊約在設計座標 x = 195 + 107）
			Hotspot tu = make_hotspot(0, 0, 0, 0, "", "");
			tu.area = Rectangle(ux, uy, ux + us, uy + us);
			tu.id = "teddy_usb";
			tu.painter = [](const Rectangle &r) {
				if(PS.teddy_cut && !PS.teddy_usb_taken) draw_usb_icon(r, al_map_rgb(60, 120, 230), al_map_rgb(25, 55, 120));
			};
			tu.on_click = [&VM]() {
				if(!PS.teddy_cut || PS.teddy_usb_taken) return;
				PS.teddy_usb_taken = true;
				VM.inventory.add("usb_blue");
				VM.set_hotspot_enabled("R1_W", "teddy_usb", false);
			};
			VM.add_hotspot("R1_W", tu);
			VM.set_hotspot_enabled("R1_W", "teddy_usb", false);
		}
		// 冷氣裡的電池：冷氣打開（特寫關掉、看得到房間）後，從出風口中間自由落下，橫躺在泰迪熊頭上；點它撿起來
		const float blen = (float)(BatteryItem::length_h * (f.y2 - f.y1)), bth = blen * (float)BatteryItem::thick_ratio;
		const float start_y = (float)f.y1 + 72;                          // 出風口（冷氣底面）的高度
		const float rest_y = bear_y2 - (teddy_ref_bottom - teddy_ref_head_top) * bs - bth + 2; // 泰迪熊頭頂（中線上）
		Hotspot ab = make_hotspot(0, 0, 0, 0, "", "");
		ab.area = Rectangle(cx - blen / 2 - 4, rest_y - 4, cx + blen / 2 + 4, rest_y + bth + 4);
		ab.id = "ac_battery";
		ab.painter = [&VM, cx, blen, bth, start_y, rest_y](const Rectangle &) {
			if(PS.ac_battery_state == 0 || PS.ac_battery_state == 4) return;
			if(PS.ac_battery_state == 1) {
				if(VM.popup_open()) return;                                  // 還在看遙控器特寫：等關掉再掉，玩家才看得到
				PS.ac_battery_state = 2;
				PS.ac_battery_fall_start = al_get_time();
			}
			float y = rest_y;
			if(PS.ac_battery_state == 2) {
				const double t = al_get_time() - PS.ac_battery_fall_start, g = 1800;   // 自由落體 y = y0 + g t^2 / 2（像素／秒²）
				y = (float)(start_y + g * t * t / 2);
				if(y >= rest_y) { y = rest_y; PS.ac_battery_state = 3; }
			}
			BatteryItem::draw_battery(Rectangle(cx - blen / 2, y, cx + blen / 2, y + bth), false);
		};
		ab.on_click = [&VM]() {
			if(PS.ac_battery_state != 3) return;
			PS.ac_battery_state = 4;
			VM.inventory.add(ItemId::battery);
		};
		VM.add_hotspot("R1_W", ab);
	}
}

/**
 * @brief 8 面的壁紙和牆上的背景裝飾（鏡子、畫、沙發），都不能點。
 * @details 從 build_room_views 拆出來的一段（2026-12-19 整理程式碼），由 build_room_views 依序呼叫，順序不能換
 * （後加的熱點蓋在先加的上面）。
 */
static void
setup_wall_decor(ViewManager &VM) {
	// 壁紙（使用者 2026-12-18 給的圖）：先只貼第 8 面，同一天改成 8 個面的牆和天花板全部鋪滿，地板鋪淺紅地毯
	for(const char *wv : {"R1_N", "R1_E", "R1_S", "R1_W", "R2_N", "R2_E", "R2_S", "R2_W"})
		VM.get_view(wv)->wallpaper_path = "./assets/image/wallpaper.png";
	// 第 8 面牆上編號「8」的右下方掛一面古典橢圓鏡（使用者 2026-12-18 要求，當背景、不能點）
	VM.get_view("R2_W")->wall_decor = [](const Rectangle &f) {
		const float w = f.x2 - f.x1, h = f.y2 - f.y1;
		draw_oval_mirror(f.x1 + w * 0.68f, f.y1 + h * 0.48f, w * 0.068f, h * 0.15f);
	};
	// 第 2 面牆正中央掛名畫《創世紀》（米開朗基羅《創造亞當》，公有領域，圖從 Wikimedia Commons 下載；使用者 2026-12-18 要求），
	// 外面一樣是古典金框（跟第 3 面的空畫框同樣式）。畫在數字「2」下面，當背景、不能點
	VM.get_view("R1_E")->wall_decor = [](const Rectangle &f) {
		const float w = f.x2 - f.x1, h = f.y2 - f.y1, cx = (f.x1 + f.x2) / 2, cy = f.y1 + h * 0.57f;
		const float fw = h * 0.037f;
		ALLEGRO_BITMAP *img = ImageCenter::get_instance()->get("./assets/image/creation_of_adam.jpg");
		float hx = w * 0.27f, hy = hx * 581 / 1280;
		if(img) {
			hy = hx * al_get_bitmap_height(img) / al_get_bitmap_width(img);
			al_draw_scaled_bitmap(img, 0, 0, al_get_bitmap_width(img), al_get_bitmap_height(img), cx - hx, cy - hy, hx * 2, hy * 2, 0);
		}
		draw_empty_frame(cx, cy, hx, hy, fw);
	};
	// 第 6 面牆正中央靠牆放一張皮沙發（使用者 2026-12-18 要求，高到層架第二格的頂；當背景、不能點），
	// 跟其他背景裝飾一樣用 4 倍大小畫在暫存圖上再縮小（反鋸齒）
	{
		const Rectangle f = VM.front_wall();
		RoomProjection R;
		R.W = VM.scene_width();
		R.H = f.y1 / 0.0625; // front_wall() 的上緣在畫面 6.25% 高
		R.fx1 = f.x1; R.fy1 = f.y1; R.fx2 = f.x2; R.fy2 = f.y2;
		float bx1, by1, bx2, by2, tmp;
		R.at(sofa_t, sofa_u1, 0, bx1, by2);
		R.at(sofa_t, sofa_u2, 0, bx2, tmp);
		R.at(0, 0.5, sofa_back_h, tmp, by1);
		const float cx = (bx1 + bx2) / 2, cy = (by1 + by2) / 2, hw = (bx2 - bx1) / 2 + 8, hh = (by2 - by1) / 2 + 8;
		VM.get_view("R2_E")->wall_decor = [R, cx, cy, hw, hh](const Rectangle &f) {
			// 同一面牆上（使用者 2026-12-18 要求，當背景、不能點）：數字「6」右邊一面古典圓鏡、左下角一面破掉的古典橢圓鏡（銅框，只剩四片碎鏡）
			const float w = f.x2 - f.x1, h = f.y2 - f.y1;
			draw_oval_mirror(f.x1 + w * 0.72f, f.y1 + h * 0.22f, h * 0.085f, h * 0.085f);
			draw_broken_oval_mirror(f.x1 + w * 0.19f, f.y1 + h * 0.4f, w * 0.09f, h * 0.171f); // 使用者要求放大 1.8 倍
			draw_wall_mirror_cached("sofa", cx, cy, hw, hh, [R, cx, cy](float x, float y, float s) {
				ALLEGRO_TRANSFORM old, t;
				al_copy_transform(&old, al_get_current_transform());
				al_identity_transform(&t);
				al_translate_transform(&t, -cx, -cy);
				al_scale_transform(&t, s, s);
				al_translate_transform(&t, x, y);
				al_compose_transform(&t, &old);
				al_use_transform(&t);
				draw_sofa(R);
				al_use_transform(&old);
			});
		};
	}
	// 第 3 面牆上編號「3」的右邊掛一幅海盜船長的畫（使用者 2026-12-18 提供的圖，裁掉原本的金框），外面是木頭畫框；當背景、不能點
	VM.get_view("R1_S")->wall_decor = [](const Rectangle &f) {
		const float w = f.x2 - f.x1, h = f.y2 - f.y1, cx = f.x1 + w * 0.76f, cy = f.y1 + h * 0.31f, fw = h * 0.03f;
		ALLEGRO_BITMAP *img = ImageCenter::get_instance()->get("./assets/image/pirate_painting.png");
		const float hx = h * 0.15f, hy = img ? hx * al_get_bitmap_height(img) / al_get_bitmap_width(img) : hx * 0.67f;
		draw_wall_mirror_cached("pirate", cx, cy, hx + fw + 10, hy + fw + 10, [img, hx, hy, fw](float x, float y, float s) {
			if(img)
				al_draw_scaled_bitmap(img, 0, 0, al_get_bitmap_width(img), al_get_bitmap_height(img),
					x - hx * s, y - hy * s, hx * 2 * s, hy * 2 * s, 0);
			draw_wood_frame_raw(x, y, hx * s, hy * s, fw * s);
		});
	};
	// 第 4 面牆（使用者 2026-12-18 要求，當背景、不能點）：編號「4」的右下方一面古典方形鏡，鏡子裡有一個手掌的陰影
	// （原本是橢圓鏡，同一天改成方的；左上角本來還有一面小橢圓鏡，後來刪掉）
	VM.get_view("R1_W")->wall_decor = [](const Rectangle &f) {
		const float w = f.x2 - f.x1, h = f.y2 - f.y1;
		draw_rect_mirror(f.x1 + w * 0.68f, f.y1 + h * 0.48f, w * 0.068f, h * 0.15f);
	};
	// 牆上還空的地方隨機加上各種樣式的鏡子（使用者 2026-12-18 要求，當背景、不能點），疊在每面原本的背景裝飾後面畫
	{
		auto add_decor = [&VM](const char *id, std::function<void(const Rectangle &)> fn) {
			View *v = VM.get_view(id);
			auto old = v->wall_decor;
			v->wall_decor = [old, fn](const Rectangle &f) { if(old) old(f); fn(f); };
		};
		// 第 1 面：太陽鏡刪掉，拱形木框鏡移到原本太陽鏡的位置（密碼板右上方）
		add_decor("R1_N", [](const Rectangle &f) {
			const float w = f.x2 - f.x1, h = f.y2 - f.y1;
			draw_style_mirror("arch", f.x1 + w * 0.770f, f.y1 + h * 0.228f, h * 0.0709f, h * 0.1267f);
		});
		// 第 5 面：左門和櫃子之間一面金色橢圓鏡（數字 5 右邊的八角鏡刪掉）
		add_decor("R2_N", [](const Rectangle &f) {
			const float w = f.x2 - f.x1, h = f.y2 - f.y1;
			draw_style_mirror("oval", f.x1 + w * 0.242f, f.y1 + h * 0.481f, h * 0.0676f, h * 0.1081f);
		});
		// 第 7 面：太陽鏡刪掉，拱形木框鏡移到原本太陽鏡的位置（層架右上方）
		add_decor("R2_S", [](const Rectangle &f) {
			const float w = f.x2 - f.x1, h = f.y2 - f.y1;
			draw_style_mirror("arch", f.x1 + w * 0.275f, f.y1 + h * 0.245f, h * 0.0676f, h * 0.1216f);
		});
		add_decor("R2_W", [](const Rectangle &f) {
			const float w = f.x2 - f.x1, h = f.y2 - f.y1;
			draw_style_mirror("porthole", f.x1 + w * 0.242f, f.y1 + h * 0.245f, h * 0.0608f, h * 0.0000f);
		});
	}
}

/**
 * @brief 第 8 面：電腦桌（螢幕、滑鼠、綠色 USB、插數字鍵盤）。
 * @details 從 build_room_views 拆出來的一段（2026-12-19 整理程式碼），由 build_room_views 依序呼叫，順序不能換
 * （後加的熱點蓋在先加的上面）。
 */
static void
setup_face8_computer_desk(ViewManager &VM) {
	// 第 8 面牆（R2_W）：靠牆、稍微偏左放一張電腦桌（照使用者給的參考圖，另外加一個滑鼠）
	{
		const Rectangle f = VM.front_wall();
		RoomProjection R;
		R.W = VM.scene_width();
		R.H = f.y1 / 0.0625; // front_wall() 的上緣在畫面 6.25% 高
		R.fx1 = f.x1; R.fy1 = f.y1; R.fx2 = f.x2; R.fy2 = f.y2;
		float x1, y1, x2, y2, tmp;
		R.at(desk_t2, desk_u1, desk_top, x1, y1);                            // 桌面前緣的左邊
		R.at(desk_t2, desk_u2, desk_top, x2, tmp);                           // 桌面前緣的右邊
		y1 -= desk_top_depth + 7 + 20 + desk_monitor_h;                      // 往上到螢幕上緣
		R.at(desk_t2 * 0.55, 0.5, 0, tmp, y2);                               // 往下到底座
		y2 += 20;
		Hotspot desk = make_hotspot(0, 0, 0, 0, "", "");
		desk.area = Rectangle(x1, y1, x2, y2);
		desk.painter = [R](const Rectangle &) { draw_computer_desk(R); };
		desk.id = "computer_desk";
		desk.zoom = "desk"; // 點電腦桌打開特寫（DeskCloseup，只放大桌面）
		VM.add_hotspot("R2_W", desk);
		// 桌上的綠色 USB：點了撿進物品欄，桌上就不畫它
		float ux1, uy1, ux2, uy2;
		desk_top_point(R, gusb_a1, gusb_b1, ux1, uy1);
		desk_top_point(R, gusb_a2, gusb_b2, ux2, uy2);
		auto gusb = make_usb_item("usb_green", "Green USB", al_map_rgb(70, 200, 80), al_map_rgb(25, 105, 35),
			[](ViewManager &) { PS.green_usb_taken = true; }); // 外觀由電腦桌畫，撿走後桌上就不畫
		const Rectangle usb_area(ux1 - 6, uy1 - 6, ux2 + 6, uy2 + 4 + 6);
		gusb->place("R2_W", usb_area);
		PickupItem *usb_ptr = gusb.get();
		VM.add_item(std::move(gusb));
		//   desk：第 8 面電腦桌的特寫，特寫裡也可以撿綠色 USB
		// 特寫範圍：左右跟桌面一樣寬，上面到螢幕上緣，下面到桌面前緣板子的下緣（桌腳以下不放大）
		float fx, fy;
		R.at(desk_t2, desk_u1, desk_top, fx, fy);
		const Rectangle focus(desk.area.x1 - 8, desk.area.y1 - 8, desk.area.x2 + 8, fy + 9);
		// 數字鍵盤在房間畫面上的範圍（四個角的外框）
		float kx[4], ky[4];
		desk_top_point(R, keypad_a1, keypad_b1, kx[0], ky[0]);
		desk_top_point(R, keypad_a2, keypad_b1, kx[1], ky[1]);
		desk_top_point(R, keypad_a1, keypad_b2, kx[2], ky[2]);
		desk_top_point(R, keypad_a2, keypad_b2, kx[3], ky[3]);
		const Rectangle keypad_area(*std::min_element(kx, kx + 4) - 2, *std::min_element(ky, ky + 4) - 2,
			*std::max_element(kx, kx + 4) + 2, *std::max_element(ky, ky + 4) + 2);
		float mcx, mcy;
		desk_top_point(R, 0.66, 0.66, mcx, mcy); // 滑鼠的中心（跟 draw_computer_desk 一樣）
		const Rectangle mouse_rect(mcx - 11, mcy - 9, mcx + 11, mcy + 11);
		VM.add_popup("desk", std::make_unique<DeskCloseup>(VM, focus, [R]() { draw_computer_desk(R); }, usb_ptr, usb_area, keypad_area, desk_screen_rect(R), mouse_rect));
		//   keypad：數字鍵盤的特寫，從電腦桌特寫點鍵盤打開，每個鍵都能按
		VM.add_popup("keypad", std::make_unique<KeypadCloseup>(VM));
	}
}

/**
 * @brief 第 7 面：書桌、抽屜和剪刀、上方的鏡子和兩片置物板、三角鏡貼紙。
 * @details 從 build_room_views 拆出來的一段（2026-12-19 整理程式碼），由 build_room_views 依序呼叫，順序不能換
 * （後加的熱點蓋在先加的上面）。
 */
static void
setup_face7_study_desk(ViewManager &VM) {
	// 第 7 面牆（R2_S）：正中間一張書桌，書桌上方牆上一面鏡子，再上去兩片木色置物板，一片在紅線正下方、一片在紅線上方（照使用者草圖）
	{
		const Rectangle f = VM.front_wall();
		RoomProjection R;
		R.W = VM.scene_width();
		R.H = f.y1 / 0.0625;
		R.fx1 = f.x1; R.fy1 = f.y1; R.fx2 = f.x2; R.fy2 = f.y2;
		float x1, y1, x2, y2, tmp;
		R.at(study_t2, study_u1, 0, x1, y2);     // 左下：前面桌腳落地的地方
		R.at(study_t2, study_u2, 0, x2, tmp);
		R.at(0, 0.5, laser_height, tmp, y1);
		Hotspot desk = make_hotspot(0, 0, 0, 0, "", "");
		desk.area = Rectangle(x1 - 12, y1 - 100, x2 + 12, y2);
		desk.painter = [R](const Rectangle &) { draw_study_desk(R); };
		desk.id = "study_desk";
		VM.add_hotspot("R2_S", desk);
		// 書桌的兩個抽屜（使用者 2026-12-18 要求）：點抽屜拉開，再點抽屜正面推回去；右邊抽屜裡有剪刀，點了收進物品欄
		VM.add_item(make_scissors_item());
		for(int k = 0; k < 2; ++k) {
			const Rectangle d = study_drawer_rect(R, k);
			Hotspot dr = make_hotspot(0, 0, 0, 0, "", "");
			dr.area = Rectangle(d.x1 - 3, d.y1, d.x2 + 3, d.y2 + study_drawer_pull + 3);
			dr.id = k == 0 ? "study_drawer_left" : "study_drawer_right";
			dr.painter = [](const Rectangle &) {}; // 外觀由 draw_study_desk 畫
			dr.on_click = [k]() { PS.study_drawer_open[k] = !PS.study_drawer_open[k]; };
			VM.add_hotspot("R2_S", dr);
		}
		Hotspot sc = make_hotspot(0, 0, 0, 0, "", "");
		sc.area = study_drawer_inside(R, 1);
		sc.id = "study_scissors";
		sc.painter = [](const Rectangle &) {}; // 外觀由 draw_study_desk 畫
		sc.on_click = [&VM]() {
			if(!PS.study_drawer_open[1] || PS.scissors_taken) { PS.study_drawer_open[1] = !PS.study_drawer_open[1]; return; } // 沒剪刀時跟點抽屜一樣
			PS.scissors_taken = true;
			VM.inventory.add(ItemId::scissors);
		};
		VM.add_hotspot("R2_S", sc);

		// 下層置物板頂面和紅線交界的牆上，一張藍色貼紙（原本是黑色正方形，使用者 2026-12-17 要求）：
		// 拿著三角鏡點它，三角鏡的黑色面自動貼齊這個黑色正方形，站在置物板上（draw_pad7）
		float px, py;
		R.at(0, 0.5, laser_height, px, py);
		const float side = 30;
		const Rectangle sq(px - side / 2, py + 6 - side, px + side / 2, py + 6); // 下緣 = 置物板頂面後緣（紅線下 6 像素）
		Hotspot pad = make_hotspot(0, 0, 0, 0, "", "");
		const float mh = pad7_mirror_h, mw = mh * 36 / 42; // 貼上去的三角鏡比黑色正方形大，點擊範圍包住它
		float tx, shelf_y; // 下層置物板頂面後緣（對齊牆上第二條橫線），三角鏡站在這裡；貼紙位置不動
		R.at(0, 0.5, study_shelf2_h, tx, shelf_y);
		pad.area = Rectangle(px - mw / 2 - 6, std::min<double>(sq.y1, shelf_y + 6 - mh) - 6, px + mw / 2 + 6, shelf_y + 16);
		pad.id = "mirror_pad7";
		pad.painter = [sq, shelf_y](const Rectangle &) { draw_pad7(sq, shelf_y); };
		pad.on_use = [&VM](const std::string &item) {
			if((item != ItemId::tri_mirror1 && item != ItemId::tri_mirror2) || !PS.pad7_mirror.empty()) return false;
			VM.inventory.remove(item);
			PS.pad7_mirror = item;
			update_green_pattern(VM); // 綠色雷射開著的話換成 green_2
			check_laser_box(VM);
			return true;
		};
		VM.add_hotspot("R2_S", pad);
	}
}

/**
 * @brief 角落斜放的鏡子、角落的層架、層架上的數字鍵盤。
 * @details 從 build_room_views 拆出來的一段（2026-12-19 整理程式碼），由 build_room_views 依序呼叫，順序不能換
 * （後加的熱點蓋在先加的上面）。
 */
static void
setup_corner_mirrors_and_shelves(ViewManager &VM) {
	// 鏡子：斜放在角落。每個角落會出現在相鄰的兩個視角裡（例如西北角 = 朝北的左邊 = 朝西的右邊）
	auto mirror_at = [&VM](const std::string &room, const std::string &corner) {
		// corner：NW、NE、SE、SW
		if(corner == "NW") { VM.get_view(room + "_N")->mirror_left = true;  VM.get_view(room + "_W")->mirror_right = true; }
		if(corner == "NE") { VM.get_view(room + "_E")->mirror_left = true;  VM.get_view(room + "_N")->mirror_right = true; }
		if(corner == "SE") { VM.get_view(room + "_S")->mirror_left = true;  VM.get_view(room + "_E")->mirror_right = true; }
		if(corner == "SW") { VM.get_view(room + "_W")->mirror_left = true;  VM.get_view(room + "_S")->mirror_right = true; }
	};
	mirror_at("R1", "NW");
	mirror_at("R2", "NW");
	mirror_at("R2", "SW");

	// 層架：放在角落，對應的兩個視角都看得到（R1_N 右邊 = 東北角、R2_E 右邊 = 東南角）
	auto shelf_at = [&VM](const std::string &room, const std::string &corner) {
		if(corner == "NW") { VM.get_view(room + "_N")->shelf_left = true;  VM.get_view(room + "_W")->shelf_right = true; }
		if(corner == "NE") { VM.get_view(room + "_E")->shelf_left = true;  VM.get_view(room + "_N")->shelf_right = true; }
		if(corner == "SE") { VM.get_view(room + "_S")->shelf_left = true;  VM.get_view(room + "_E")->shelf_right = true; }
		if(corner == "SW") { VM.get_view(room + "_W")->shelf_left = true;  VM.get_view(room + "_S")->shelf_right = true; }
	};
	shelf_at("R1", "NE");
	shelf_at("R2", "SE");
	// 數字鍵盤（使用者 2026-12-16 要求從電腦桌搬過來）：隔間二東南角層架下面數來第二層，第 6 面（右邊層架）和第 7 面（左邊層架）都看得到。
	// 點了撿進物品欄，再拿去電腦桌特寫插上電腦
	VM.get_view("R2_E")->keypad_right = true;
	VM.get_view("R2_S")->keypad_left = true;
	{
		auto kp = make_keypad_item();
		kp->place("R2_E", VM.shelf_keypad_area(false));
		kp->place("R2_S", VM.shelf_keypad_area(true));
		VM.add_item(std::move(kp));
	}
}

/**
 * @brief 第 1、2 面之間的層架：第一顆魔方和電池座、紅色 USB、308 密碼櫃。
 * @details 從 build_room_views 拆出來的一段（2026-12-19 整理程式碼），由 build_room_views 依序呼叫，順序不能換
 * （後加的熱點蓋在先加的上面）。
 */
static void
setup_face1_2_shelf(ViewManager &VM) {
	// 機關：第 1、2 面牆之間（隔間一東北角）層架的第二層，放著魔術方塊和旁邊的電池座（放一顆電池）
	// 東北角 = 朝北(R1_N)的右邊層架 = 朝東(R1_E)的左邊層架，兩個視角都要放熱點
	VM.get_view("R1_N")->rubik_right = 1;
	VM.get_view("R1_E")->rubik_left = 1;
	// 同一個層架（隔間一東北角）的最下層放一個紅色 USB（使用者 2026-12-16 要求）
	VM.get_view("R1_N")->usb_right = true;
	VM.get_view("R1_E")->usb_left = true;
	// 紅色 USB：第 1、2 面都看得到，兩邊都放熱點；撿走後兩邊都不畫、熱點都關掉
	{
		auto usb = make_usb_item("usb_red", "Red USB", al_map_rgb(235, 50, 55), al_map_rgb(120, 20, 25),
			[](ViewManager &vm) { vm.get_view("R1_N")->usb_right = false; vm.get_view("R1_E")->usb_left = false; });
		usb->place("R1_N", VM.shelf_usb_area(false)); // 外觀由層架畫好了
		usb->place("R1_E", VM.shelf_usb_area(true));
		VM.add_item(std::move(usb));
	}
	// 藍色 USB（使用者 2026-12-18 要求）：用來打開第 3 面藍色抽屜。原本放在開局物品欄，
	// 同一天改成藏在泰迪熊肚子裡：用剪刀點泰迪熊才會掉在熊旁邊的地上（teddy_usb 熱點）
	VM.add_item(make_usb_item("usb_blue", "Blue USB", al_map_rgb(60, 120, 230), al_map_rgb(25, 55, 120), nullptr));
	// 紅色 USB 上面那層放一個密碼櫃（使用者 2026-12-18 要求）：第 1、2 面都看得到，點了打開特寫轉密碼 308，裡面目前空的
	VM.get_view("R1_N")->safe_right = true;
	VM.get_view("R1_E")->safe_left = true;
	ShelfSafeCloseup::safe_holes[0] = ShelfSafeCloseup::safe_holes[1] = ShelfSafeCloseup::safe_holes[2] = -1;
	VM.add_popup("shelf_safe", std::make_unique<ShelfSafeCloseup>(VM));
	for(const auto &vl : {std::make_pair("R1_N", false), std::make_pair("R1_E", true)}) {
		Hotspot safe = make_hotspot(0, 0, 0, 0, "", "");
		safe.area = VM.shelf_safe_area(vl.second);
		safe.id = "shelf_safe";
		safe.zoom = "shelf_safe";
		safe.painter = [](const Rectangle &) {}; // 外觀由層架畫好了（ViewManager::draw_shelf_items）
		VM.add_hotspot(vl.first, safe);
	}
}

/**
 * @brief 道具：開局就在物品欄的、藏在各處等著撿的（電池、磁扣、鑰匙、海報、黑方塊、手鏡、灰色 USB、櫃子鑰匙、三角鏡）。
 * @details 從 build_room_views 拆出來的一段（2026-12-19 整理程式碼），由 build_room_views 依序呼叫，順序不能換
 * （後加的熱點蓋在先加的上面）。
 */
static void
setup_items(ViewManager &VM) {
	// 電池：三顆一開始就直接放在物品欄裡（使用者 2026-12-16 要求），不再放在地上。
	// 三顆外觀一樣、道具名稱不同，對電池座的用法共通（ItemId::is_battery）
	{
		const std::pair<const char *, const char *> batteries[3] = {
			{ItemId::battery, "Battery"}, {ItemId::battery2, "Battery"}, {ItemId::battery3, "Battery"}}; // 物品欄都只顯示 Battery（使用者 2026-12-18 要求）
		// 2026-12-18 改：第三顆不在物品欄，放在第 5 面層架最下層的左邊（在第 5 面那段程式加，熱點才會蓋在櫃子上面）
		// 2026-12-18 再改：開局只放第一顆，Battery 2 不出現；總共 3 顆：開局、第 5 面上鎖櫃子（Battery 3）、遙控器背面（Battery 4）
		for(int i = 0; i < 2; ++i) {
			VM.add_item(std::make_unique<BatteryItem>(batteries[i].first, batteries[i].second)); // 沒有 place()，房間裡不會出現
			// 2026-12-18 再改：開局那顆（battery）不放物品欄，藏在第 4 面冷氣裡，冷氣打開掉到泰迪熊上（ac_battery 熱點）
		}
	}
	// 感應磁扣（proposal 關卡五）：第 3 面雷射箱三顆燈都亮、箱子打開後在裡面拿
	VM.add_item(make_key_card_item());
	VM.add_popup(ItemId::key_card, std::make_unique<KeyCardCloseup>()); // 物品欄點兩下看卡片特寫（可以翻面）
	// 隔間門的鑰匙：一開始就在物品欄裡（使用者 2026-12-16 要求），房間裡不會出現
	VM.add_item(make_key_item());
	// 三原色海報：貼在隔間門背面，撕下來才放進物品欄（peel_door_poster）
	VM.add_item(make_color_poster_item());
	// 2026-12-18 改：金色鑰匙不在開局物品欄，放在第 1 面層架的 308 密碼櫃裡（ShelfSafeCloseup 裡點來撿）
	// 冷氣遙控器（使用者 2026-12-18 要求額外做的）：先直接放在物品欄，用途和放的位置還沒定
	VM.add_item(make_black_cube_item()); // 魔方陣 B 格裡的純黑方塊（MagicCloseup 裡撿）
	// 遙控器 2026-12-18 改：放在第 5 面上鎖櫃子的右邊（加在第 5 面那段程式，熱點才會蓋在櫃子上面）
	// 第二關的長方形鏡子（使用者 2026-12-18 要求）：先放在開局物品欄
	VM.add_item(make_hand_mirror_item());
	// 2026-12-18 改：鏡子不在開局物品欄，放在第 3 面紅色抽屜的 7698 密碼箱裡（DrawerCloseup 裡點來撿）
	VM.add_popup(ItemId::hand_mirror, std::make_unique<HandMirrorCloseup>()); // 物品欄點兩下看鏡子特寫
	{
		// 遙控器的電池（Battery 4）：2026-12-18 使用者要求先拿出來放在開局物品欄，遙控器裡兩個凹槽都是空的
		auto b4 = std::make_unique<BatteryItem>(ItemId::battery4, "Battery");
		PickupItem *b4_ptr = b4.get();
		VM.add_item(std::move(b4));
		// 2026-12-18 再改：不放開局物品欄，放在第 3 面藍色抽屜裡（DrawerCloseup 裡點來撿）
		VM.add_popup(ItemId::ac_remote, std::make_unique<AcRemoteCloseup>(VM, b4_ptr)); // 物品欄點兩下看遙控器特寫（可以翻面）
	}
	// 灰色 USB（使用者 2026-12-17 要求，顏色跟第一關魔方陣櫃子一樣的金屬灰）：一開始就在物品欄，用途還沒定
	// 2026-12-18 改：不在開局物品欄，放在第 5 面 873 密碼箱裡（DigitBoxCloseup 裡點來撿）
	{
		auto gu = make_usb_item(ItemId::usb_gray, "Gray USB", al_map_rgb(200, 200, 205), al_map_rgb(110, 110, 118),
			[](ViewManager &) { PS.box_usb_taken = true; });
		box_usb_item = gu.get();
		VM.add_item(std::move(gu));
	}
	// 第 5 面櫃子的鑰匙：銀色（跟金色的隔間門鑰匙不同，使用者要求），拿它點第 5 面的櫃子就打開。
	// 2026-12-18 使用者要求改成藏在三原色海報背面：海報撕下來後在物品欄特寫翻到背面，點鑰匙才撿起來
	{
		auto ck = make_key_item(ItemId::cabinet_key, "Key", al_map_rgb(195, 198, 205), al_map_rgb(95, 98, 105));
		PickupItem *ck_ptr = ck.get();
		VM.add_item(std::move(ck));
		VM.add_popup(ItemId::color_poster, std::make_unique<ColorPosterCloseup>(VM, ck_ptr)); // 物品欄點兩下看海報特寫（可以翻面）
	}
	// 兩個三角鏡（使用者 2026-12-17 草圖）：放在第 1 面魔方陣 5 那格裡，打開後在特寫裡點來撿（pick_tri_mirror）
	VM.add_item(make_tri_mirror_item(ItemId::tri_mirror1, "Triangle Mirror"));
	VM.add_item(make_tri_mirror_item(ItemId::tri_mirror2, "Triangle Mirror 2"));
	for(int k = 0; k < 2; ++k) {
		const bool left = (k == 1);
		const std::string view = left ? "R1_E" : "R1_N";
		Hotspot cube = make_hotspot(0, 0, 0, 0, "", "");
		cube.area = VM.rubik_area(left);
		cube.invisible = true; // 外觀由層架畫好了
		cube.id = "rubik_cube";
		cube.zoom = "rubik";
		VM.add_hotspot(view, cube);
		Hotspot holder = make_hotspot(0, 0, 0, 0, "", "");
		holder.area = VM.battery_holder_area(left);
		holder.invisible = true;
		holder.id = "battery_holder";
		holder.zoom = "rubik";
		VM.add_hotspot(view, holder);
	}
}

/**
 * @brief 第 3、5 面：牆上的小正方形鏡子、擋在前面的薄箱子、第 3 面抽屜櫃、第 5 面 873 密碼箱和櫃子。
 * @details 從 build_room_views 拆出來的一段（2026-12-19 整理程式碼），由 build_room_views 依序呼叫，順序不能換
 * （後加的熱點蓋在先加的上面）。
 */
static void
setup_face3_face5_boxes(ViewManager &VM) {
	square_mirror(VM, "R1_S");

	// 第 3 面牆（R1_S）：跟第 5 面一樣，小正方形鏡子前面擋著保險箱材質的薄箱子，下面是三層抽屜櫃（用把手，沒有鎖）（照使用者草圖）
	{
		const Rectangle m = center_square(VM);
		const Rectangle f = VM.front_wall();
		const double cx = (m.x1 + m.x2) / 2;
		Hotspot box = make_hotspot(0, 0, 0, 0, "", "");
		box.area = Rectangle(m.x1 - 3, m.y1 - 3, m.x2 + 3, m.y2 + 3);
		box.painter = draw_laser_box; // 斜放的雷射箱（使用者 2026-12-17 草圖）
		box.id = "mirror_box_3";
		// 打開後點箱子：拿走裡面的卡片，順便打開卡片特寫
		box.on_click = [&VM]() {
			if(!PS.laser_box_open || PS.key_card_taken) return;
			PS.key_card_taken = true;
			VM.inventory.add(ItemId::key_card);
			VM.open_popup(ItemId::key_card);
		};
		Hotspot cab = make_hotspot(0, 0, 0, 0, "", "");
		cab.area = Rectangle(cx - 95, m.y2 + 3, cx + 95, f.y2 + 8);
		cab.painter = draw_drawer_cabinet;
		cab.id = "drawer_cabinet";
		cab.zoom = "drawers"; // 點了打開抽屜櫃的特寫（使用者 2026-12-16 要求）
		// 手上拿著 USB 直接點房間裡的抽屜也可以打開（看滑鼠點在哪個抽屜）
		const Rectangle cab_area = cab.area;
		cab.on_use = [&VM, cab_area](const std::string &item) {
			return try_open_drawer(VM, drawer_at(cab_area, DataCenter::get_instance()->mouse), item);
		};
		VM.add_hotspot("R1_S", cab);
		VM.add_popup("drawers", std::make_unique<DrawerCloseup>(VM, cab_area)); // 抽屜櫃的特寫
		VM.add_hotspot("R1_S", box);
	}
	square_mirror(VM, "R2_N");

	// 第 5 面牆（R2_N）：小正方形鏡子前面擋著一個保險箱材質的薄箱子（正面跟鏡子一樣大），箱子放在一個比它寬的上鎖櫃子上（照使用者草圖）
	{
		const Rectangle m = center_square(VM);
		const Rectangle f = VM.front_wall();
		Hotspot box = make_hotspot(0, 0, 0, 0, "", "");
		box.area = Rectangle(m.x1 - 3, m.y1 - 3, m.x2 + 3, m.y2 + 3); // 比鏡子大一點點，把鏡子的外框也蓋住
		box.painter = draw_box_digits;
		box.id = "mirror_box";
		box.zoom = "digit_box"; // 點箱子打開特寫，在特寫裡點數字的每一段
		VM.add_popup("digit_box", std::make_unique<DigitBoxCloseup>(VM, box.area));
		Hotspot cab = make_hotspot(0, 0, 0, 0, "", "");
		const double cx = (m.x1 + m.x2) / 2;
		cab.area = Rectangle(cx - 95, m.y2 + 3, cx + 95, f.y2 + 8); // 比箱子寬（使用者要求自然一點），從箱子底下到地板
		cab.painter = draw_locked_cabinet;
		cab.id = "locked_cabinet";
		// 上鎖：拿櫃子鑰匙點櫃子就打開（鑰匙從物品欄拿掉），裡面目前是空的
		cab.on_use = [&VM](const std::string &item) {
			if(item != ItemId::cabinet_key || PS.cabinet5_right_open) return false;
			VM.inventory.remove(item);
			PS.cabinet5_right_open = true; // 插入鑰匙：只有右門彈開
			if(!VM.inventory.has(ItemId::ac_remote)) VM.set_hotspot_enabled("R2_N", ItemId::ac_remote, true); // 露出右邊的遙控器
			return true;
		};
		// 點櫃子：還鎖著就說鎖著；右門開了、左門還關著就打開左門
		cab.on_click = [&VM]() {
			if(!PS.cabinet5_right_open) VM.show_message("It's locked.");
			else if(!PS.cabinet5_left_open) {
				PS.cabinet5_left_open = true;
				if(!VM.inventory.has(ItemId::battery3)) VM.set_hotspot_enabled("R2_N", ItemId::battery3, true); // 露出櫃子裡的電池
			}
		};
		VM.add_hotspot("R2_N", cab);
		VM.add_hotspot("R2_N", box);
		// 第三顆電池：放在上鎖櫃子裡的左邊（使用者 2026-12-18 要求），左門打開才看得到、點了撿起來
		{
			const float y1 = cab.area.y1, y2 = cab.area.y2, top_y2 = y1 + (y2 - y1) / 3;
			const float fy = top_y2 - 8; // 櫃子裡的底板（同 draw_locked_cabinet 的 dy2 再往後一點）
			const float len = BatteryItem::length_h * (f.y2 - f.y1), th = len * BatteryItem::thick_ratio, bx = cab.area.x1 + 22;
			const float pad = BatteryItem::pad;
			auto b3 = std::make_unique<BatteryItem>(ItemId::battery3, "Battery");
			b3->place("R2_N", Rectangle(bx - pad, fy - th - pad, bx + len + pad, fy + pad));
			VM.add_item(std::move(b3));
			VM.set_hotspot_enabled("R2_N", ItemId::battery3, false); // 左門開了才打開
		}
		// 冷氣遙控器：直立放在上鎖櫃子的右半邊（使用者 2026-12-18 要求），右門開了才看得到、點了撿起來
		{
			const float y1 = cab.area.y1, y2 = cab.area.y2, top_y2 = y1 + (y2 - y1) / 3;
			const float floor_y = top_y2 - 5, h = (top_y2 - y1) * 0.62f, w = h * 0.42f;
			const float rx = cab.area.x1 + (cab.area.x2 - cab.area.x1) * 0.72f; // 右半邊中間
			auto ac = std::make_unique<AcRemoteItem>();
			ac->place("R2_N", Rectangle(rx - w / 2, floor_y - h, rx + w / 2, floor_y));
			VM.add_item(std::move(ac));
			VM.set_hotspot_enabled("R2_N", ItemId::ac_remote, false);
		}
	}
}

/**
 * @brief 第 1 面：數字方塊架子和第一關魔方陣櫃子。
 * @details 從 build_room_views 拆出來的一段（2026-12-19 整理程式碼），由 build_room_views 依序呼叫，順序不能換
 * （後加的熱點蓋在先加的上面）。
 */
static void
setup_face1_magic_square(ViewManager &VM) {
	// 第 1 面魔方陣櫃子正下方的米色架子 + 10 個寫著 0~9 的藍色小方塊（使用者 2026-12-18 草圖 IMG_0221），目前只是擺設
	{
		const Rectangle f = VM.front_wall();
		RoomProjection R;
		R.W = VM.scene_width();
		R.H = f.y1 / 0.0625;
		R.fx1 = f.x1; R.fy1 = f.y1; R.fx2 = f.x2; R.fy2 = f.y2;
		float x1, y1, x2, y2, tmp;
		R.at(red_shelf_t, red_shelf_u1, 0, x1, y2);
		R.at(red_shelf_t, red_shelf_u2, 0, x2, tmp);
		R.at(0, 0.5, red_shelf_top, tmp, y1);
		Hotspot rs = make_hotspot(0, 0, 0, 0, "", "");
		rs.area = Rectangle(x1, y1, x2, y2);
		rs.painter = [R](const Rectangle &) { draw_red_shelf(R); };
		rs.id = "red_shelf";
		rs.zoom = "num_shelf"; // 點架子打開特寫，特寫裡點方塊收進物品欄
		VM.add_hotspot("R1_N", rs);
		VM.add_popup("num_shelf", std::make_unique<NumShelfCloseup>(VM, R, rs.area));
		for(int k = 0; k < 10; ++k) {
			PS.shelf_cube_taken[k] = false;
			VM.add_item(make_num_cube_item(shelf_cubes[k].digit));
		}
	}

	// 第一關：機關 1 的魔方陣，在第 1 面牆（R1_N）。一整個立體的薄櫃子（看得到頂面和兩側），正面用門縫分成 3x3 格；
	// 中間那格（5）的位置和大小跟第 3、5 面牆的小正方形鏡子一樣
	// 格子上的字還是 proposal 示意圖的暫定內容，等決定正確盤面再改
	{
		const char *cells[9] = {"4", "C", "2",
		                        "3", "5", "A",
		                        "D", "1", "B"};
		const double step = center_square_half * 2;                         // 每格邊長 72，格子之間只有門縫
		const double frame = 12;                                     // 櫃子外框的寬度
		const Rectangle mid = center_square(VM);
		Hotspot cabinet = make_hotspot(0, 0, 0, 0, "", "");
		cabinet.area = Rectangle(mid.x1 - step - frame, mid.y1 - step - frame, mid.x2 + step + frame, mid.y2 + step + frame);
		cabinet.has_color = true;
		cabinet.color = al_map_rgb(200, 200, 205);                   // 金屬灰
		cabinet.grid = 3;
		cabinet.grid_margin = frame;
		cabinet.depth = 7;                                           // 薄櫃子：側面寬 7、頂面高約 10（照使用者草圖的角度）
		cabinet.id = "magic_cabinet";
		cabinet.zoom = "magic";                                     // 點櫃子（或上面的格子、方塊）打開特寫，再點一下關掉
		VM.add_hotspot("R1_N", cabinet);
		// 櫃子頂上的兩個紅色小方塊，寫著 "+" 和 "="：給玩家的提示（每一排加起來相等）
		// 轉 45 度斜放（不是正對玩家），字寫在朝櫃子中間的那一面
		auto hint_cube = [&VM, &cabinet](double cx, const std::string &text, bool text_on_right, const std::string &id) {
			const double w = 20, h = 21;                             // 方塊佔的範圍（小東西，擺在櫃子頂上）
			const double base = cabinet.area.y1 - cabinet.depth * 0.7;  // 下面的角放在櫃子頂面的中間
			Hotspot cube = make_hotspot(0, 0, 0, 0, "", "");
			cube.area = Rectangle(cx - w / 2, base - h, cx + w / 2, base);
			cube.has_color = true;
			cube.color = al_map_rgb(220, 70, 60);                    // 紅色
			cube.rotated = true;
			cube.text = text;
			cube.text_on_right = text_on_right;
			cube.id = id;
			cube.zoom = "magic";
			VM.add_hotspot("R1_N", cube);
		};
		hint_cube(cabinet.area.x1 + 50, "+", true, "magic_hint_plus");
		hint_cube(cabinet.area.x2 - 50, "=", false, "magic_hint_equal");
		// 九格各自是一個熱點（不另外上色，只顯示字），之後做互動用
		for(int r = 0; r < 3; ++r)
			for(int c = 0; c < 3; ++c) {
				Hotspot cell = make_hotspot(0, 0, 0, 0, "", "");
				const double dx = (c - 1) * step, dy = (r - 1) * step;
				cell.area = Rectangle(mid.x1 + dx, mid.y1 + dy, mid.x2 + dx, mid.y2 + dy);
				cell.text = cells[r * 3 + c];
				cell.id = "magic_" + std::to_string(r * 3 + c);
				cell.zoom = "magic";
				VM.add_hotspot("R1_N", cell);
			}
		// 中間那格（5）打開後的樣子：畫在九格上面
		magic5_area = mid;
		Hotspot open5 = make_hotspot(0, 0, 0, 0, "", "");
		open5.area = mid;
		open5.painter = draw_magic5_open;
		open5.id = "magic_5_open";
		open5.zoom = "magic";
		open5.on_use = [&VM](const std::string &item) { return try_door5_mirror(VM, item); };
		VM.add_hotspot("R1_N", open5);
		// B 格（右下角）刷卡的動畫和打開後的樣子：畫在九格上面（使用者 2026-12-18 要求）
		magicB_area = Rectangle(mid.x1 + step, mid.y1 + step, mid.x2 + step, mid.y2 + step);
		Hotspot openB = make_hotspot(0, 0, 0, 0, "", "");
		openB.area = magicB_area;
		openB.painter = draw_magicB;
		openB.id = "magic_B_open";
		openB.zoom = "magic";
		VM.add_hotspot("R1_N", openB);
		// USB 孔：C（上排中間）正上方的外框裡（使用者 2026-12-17 要求），拿灰色 USB 點它就插上、5 那格打開
		const double hx = (mid.x1 + mid.x2) / 2, hy = cabinet.area.y1 + frame / 2;
		magic_usb_hole = Rectangle(hx - 9, hy - 3.5, hx + 9, hy + 3.5);
		Hotspot usb = make_hotspot(0, 0, 0, 0, "", "");
		usb.area = Rectangle(hx - 13, cabinet.area.y1, hx + 13, cabinet.area.y1 + frame); // 點擊範圍比孔大一點
		const Rectangle hole = magic_usb_hole;
		usb.painter = [hole](const Rectangle &) { draw_magic_usb_hole(hole); };
		usb.id = "magic_usb_hole";
		usb.zoom = "magic";
		usb.on_use = [&VM](const std::string &item) { return try_magic_usb(VM, item); };
		VM.add_hotspot("R1_N", usb);
	}
}

/**
 * @brief 第 6、7 面之間的層架：第二顆魔方和牆上的兩格電池座。
 * @details 從 build_room_views 拆出來的一段（2026-12-19 整理程式碼），由 build_room_views 依序呼叫，順序不能換
 * （後加的熱點蓋在先加的上面）。
 */
static void
setup_face6_7_rubik2(ViewManager &VM) {
	// 機關：第 6、7 面牆之間（隔間二東南角）層架的第四格（從下數，跟第一顆同一層），放第二顆魔方，
	// 雷射口和第一顆一樣高（對準紅色輔助線）。東南角 = 朝東(R2_E)的右邊層架 = 朝南(R2_S)的左邊層架
	// 它的電池座（兩格）掛在第 6 面（東牆）上、層架旁邊，有電線接到魔方
	VM.get_view("R2_E")->rubik_right = 2;
	VM.get_view("R2_S")->rubik_left = 2;
	VM.get_view("R2_E")->wall_holder_front_right = true;
	VM.get_view("R2_S")->wall_holder_side_left = true;
	for(int k = 0; k < 2; ++k) {
		const bool left = (k == 1);
		const std::string view = left ? "R2_S" : "R2_E";
		Hotspot cube2 = make_hotspot(0, 0, 0, 0, "", "");
		cube2.area = VM.rubik_area(left);
		cube2.invisible = true;
		cube2.id = "rubik_cube2";
		cube2.zoom = "rubik2";
		VM.add_hotspot(view, cube2);
		Hotspot holder2 = make_hotspot(0, 0, 0, 0, "", "");
		holder2.area = VM.wall_holder_area(!left);
		holder2.invisible = true;
		holder2.id = "battery_holder2";
		holder2.zoom = "rubik2";
		VM.add_hotspot(view, holder2);
	}
}

/**
 * @brief 雷射的各種路線（pattern），機關改變時切換。
 * @details 從 build_room_views 拆出來的一段（2026-12-19 整理程式碼），由 build_room_views 依序呼叫，順序不能換
 * （後加的熱點蓋在先加的上面）。
 */
static void
setup_lasers(ViewManager &VM) {
	// 雷射 pattern（見 LaserPattern）：每個視角各自寫好光束的折線，不計算鏡面反射；之後機關改變時再登記別的 pattern
	//   blue_1：第一顆魔方放了電池。從東北角的魔方往西沿著北牆（第 1 面）走到西北角的鏡子，
	//           轉向往南沿著西牆（第 4 面）走到西南角（照使用者 2026-12-16 給的四面截圖和俯視圖）
	{
		LaserPattern blue;
		blue.color = al_map_rgb(91, 200, 245);
		blue.h = VM.rubik_hole_height();
		const LaserPoint hole_n = VM.rubik_hole(false), hole_e = VM.rubik_hole(true);
		// 第 1 面（朝北）：從魔方內側面的洞往左到左邊的牆，再沿著左側牆（西牆）往玩家這邊
		blue.add_path("R1_N", {hole_n, {hole_n.t, 0}, {1, 0}});
		// 第 2 面（朝東）：魔方在左邊層架，光束從正面的洞往玩家這邊、沿著左側牆（北牆）
		blue.add_path("R1_E", {hole_e, {1, 0}});
		// 往南走的那段光束不是貼著西牆，離牆有一段距離，所以在西南角會凸出到角落外面一點（使用者 2026-12-16 要求）：
		//   第 3 面西牆在右邊，離牆的距離用 u 算；第 4 面西牆是正面牆，離牆的距離用 t（深度）算
		const double off_u = 0.04, off_t = 0.4;
		// 第 3 面（朝南）：右側牆（西牆）前面，從玩家這邊走到南牆，停在右邊角落再往左一點
		blue.add_path("R1_S", {{3, 1 - off_u}, {0, 1 - off_u}}); // t = 3：延伸到畫面外，光束才會從畫面右邊進來
		// 第 4 面（朝西）：右側牆（北牆）從玩家這邊走到轉角，再橫過整面牆，停在左邊角落再往外一點（南牆上）
		blue.add_path("R1_W", {{1, 1}, {off_t, 1}, {off_t, 0}});
		VM.add_laser_pattern("blue_1", blue);

		//   blue_2：魔方陣 5 那格的門背面貼了三角鏡之後換成這個（使用者 2026-12-17 給的三面圖，點的位置都是在圖上量的）。
		//           第 1 面：光束從魔方往左走到鏡子，被鏡子反射往玩家這邊（南）；第 3 面：光束從玩家這邊射到箱子上；
		//           第 2 面和 blue_1 一樣；第 4 面看不到
		LaserPattern blue2;
		blue2.color = blue.color;
		blue2.h = blue.h;
		const Rectangle f = VM.front_wall();
		const double xa = VM.room_point(hole_n.t, 0, blue.h).x, xb = VM.room_point(hole_n.t, 1, blue.h).x;
		const double u_mirror = (f.x1 + 0.489 * (f.x2 - f.x1) - xa) / (xb - xa); // 圖上光束停在正面牆寬 48.9% 的地方（鏡子左邊）
		blue2.add_path("R1_N", {hole_n, {hole_n.t, u_mirror}});
		// 往玩家這邊的光束從橫的光束的尾端接出來（上緣中心 = 橫光束尾端的中心、上緣粗細 = 那裡的光束粗細），轉角才接得順
		{
			const Point e = VM.room_point(hole_n.t, u_mirror, blue.h);
			const double fw = f.x2 - f.x1, fh = f.y2 - f.y1;
			const double wall_h = VM.room_point(hole_n.t, u_mirror, 0).y - VM.room_point(hole_n.t, u_mirror, 1).y;
			const double half = blue.width / 2 * wall_h / fh;
			blue2.add_cone("R1_N", {(e.x - f.x1) / fw, (e.y - f.y1) / fh, half / fw, 0.5, 0.683, 0.041});
		}
		blue2.add_path("R1_E", {hole_e, {1, 0}});
		blue2.add_cone("R1_S", {0.4996, 0.440, 0.0086, 0.5, 0.691, 0.041});
		VM.add_laser_pattern("blue_2", blue2);

		//   blue_3：5 那格的門用灰色 USB 打開了、還沒貼三角鏡（使用者 2026-12-17 要求）：門開接近 90 度、伸到光束的路上，
		//           光從魔方往左走到門的背面就被擋住；第 2 面和 blue_1 一樣，第 3、4 面看不到
		LaserPattern blue3;
		blue3.color = blue.color;
		blue3.h = blue.h;
		{
			const float open_w = (magic5_area.x2 - magic5_area.x1) * magic5_door_w; // 同 draw_magic5_open
			const double x_door = magic5_area.x1 - open_w * 0.5;            // 光束那個深度打到門板的位置
			const double u_door = (x_door - xa) / (xb - xa);
			blue3.add_path("R1_N", {hole_n, {hole_n.t, u_door}});
		}
		blue3.add_path("R1_E", {hole_e, {1, 0}});
		VM.add_laser_pattern("blue_3", blue3);
	}
	//   red_1：第二顆魔方的兩格電池座放滿。從隔間二東南角魔方的紅色面（朝北）往北沿著東牆（第 6 面）走，
	//          穿過隔間門，再沿著隔間一的東牆（第 2 面）走到東北角第一顆魔方（照使用者 2026-12-16 給的五面截圖）
	//   green_1：同時打開，路徑見下面
	{
		LaserPattern red;
		red.color = al_map_rgb(255, 30, 30);
		red.h = VM.rubik_hole_height();
		// 光束在門口那面牆上的左右位置：門的寬度裡、靠東邊角落 30% 的地方（第 3 面門在左邊，第 5 面門在右邊）
		const Rectangle f = VM.front_wall();
		auto u_at = [&f](double x) { return (x - f.x1) / (f.x2 - f.x1); };
		const double u_door3 = u_at(85 + (245 - 85) * 0.3), u_door5 = u_at(975 - (975 - 815) * 0.3);
		// 第 1 面（朝北）：第一顆魔方在右邊層架，紅色面是正面，光束從正面中間往玩家這邊、延伸到畫面外
		const LaserPoint c1_n = VM.rubik_face_center(false, true);
		red.add_path("R1_N", {c1_n, {3, c1_n.u}});
		// 第 2 面（朝東）：第一顆魔方在左邊層架，紅色面是內側面，光束往右橫過整面牆、穿過右邊側牆的門
		const LaserPoint c1_e = VM.rubik_face_center(true, false);
		red.add_path("R1_E", {c1_e, {c1_e.t, 3}});
		// 第 3 面（朝南）：沿著左側牆（東牆）從玩家這邊走到正面牆左邊的門口
		red.add_path("R1_S", {{3, u_door3}, {0, u_door3}});
		// 第 5 面（朝北）：沿著右側牆（東牆）從玩家這邊走到正面牆右邊的門口
		red.add_path("R2_N", {{3, u_door5}, {0, u_door5}});
		// 第 6 面（朝東）：第二顆魔方在右邊層架，紅色面是內側面，光束往左橫過整面牆、穿過左邊側牆的門
		const LaserPoint c2_e = VM.rubik_face_center(false, false);
		red.add_path("R2_E", {c2_e, {c2_e.t, -3}});
		// 第 7 面（朝南）：第二顆魔方在左邊層架，紅色面是正面，光束往玩家這邊、延伸到畫面外
		const LaserPoint c2_s = VM.rubik_face_center(true, true);
		red.add_path("R2_S", {c2_s, {3, c2_s.u}});
		VM.add_laser_pattern("red_1", red);

		//   red_2：門開成 45 度時換成這個（使用者 2026-12-17 給的圖，點的位置都在圖上量的，用正面牆的比例）。
		//          第 6、7 面和 red_1 一樣；第 5 面光束沿東牆走到門口被門板反射、往左橫過門口；
		//          第 2 面在門板前轉一個彎（圓角）；第 3 面從門板沿著南牆橫到雷射箱的左側面；第 1、4 面看不到
		LaserPattern red2;
		red2.color = red.color;
		red2.h = red.h;
		red2.add_path("R2_E", {c2_e, {c2_e.t, -3}});
		red2.add_path("R2_S", {c2_s, {3, c2_s.u}});
		const double rh = 7.5 / 575; // 圖上光束半寬 7.5 像素（正面牆寬 575）
		red2.add_strip("R2_N", {{0.8278, 0.4450}, {0.9409, 0.4463}, {1.1791, 0.5168}}, rh);
		// 第 2 面：從門口橫過來打到門板（粗細不變），轉彎往玩家這邊射出去，越近越粗；兩段合起來是圖上的楔形
		red2.add_strip("R1_E", {{1.1922, 0.4648}, {0.9757, 0.4648}, {1.1922, 0.5293}}, rh, {rh, rh, 31.5 / 575});
		red2.add_strip("R1_S", {{0.0765, 0.4614}, {0.4513, 0.4614}}, rh);
		red2.under_views.insert("R2_N"); // 第 5 面和綠色 pattern 1 重疊的地方，綠色蓋在上面（使用者 2026-12-17 要求）
		VM.add_laser_pattern("red_2", red2);

		LaserPattern green;
		green.color = al_map_rgb(40, 220, 80);
		green.h = VM.rubik_hole_height();
		// 從第二顆魔方的綠色面（朝西）往西沿著南牆（第 7 面）走到西南角，轉向往北沿著西牆（第 8 面）走到西北角，
		// 再轉向往東沿著北牆（第 5 面）走到東北角（照使用者 2026-12-16 給的四面截圖）
		const double g_off_t = 0.05, g_off_u = 0.01, g_off_w = 0.03; // 離正面牆、側牆的距離；第 7 面離西牆的距離
		// 第 6 面（朝東）：魔方在右邊層架，綠色面是正面，光束往玩家這邊；左邊側牆（北牆）前面還有往東走到角落的那段
		const LaserPoint c2_e_green = VM.rubik_face_center(false, true);
		green.add_path("R2_E", {c2_e_green, {3, c2_e_green.u}});
		green.add_path("R2_E", {{3, g_off_u}, {g_off_t, g_off_u}});
		// 第 7 面（朝南）：魔方在左邊層架，綠色面是內側面，光束往右橫過整面牆，到右邊（西牆）前面轉向往玩家這邊
		const LaserPoint c2_s_green = VM.rubik_face_center(true, false);
		green.add_path("R2_S", {c2_s_green, {c2_s_green.t, 1 - g_off_w}, {3, 1 - g_off_w}});
		// 第 8 面（朝西）：從左邊側牆（南牆）那邊進來，貼近正面牆橫過整面牆，再沿右邊側牆（北牆）往玩家這邊出去
		green.add_path("R2_W", {{3, g_off_u}, {g_off_t, g_off_u}, {g_off_t, 1 - g_off_u}, {3, 1 - g_off_u}});
		// 第 5 面（朝北）：從左邊側牆（西牆）那邊進來，貼近正面牆往右走到右邊角落
		green.add_path("R2_N", {{3, g_off_u}, {g_off_t, g_off_u}, {g_off_t, 1}});
		VM.add_laser_pattern("green_1", green);

		//   green_2：第 7 面的置物板貼了三角鏡之後換成這個（使用者 2026-12-17 給的三面圖，點的位置在圖上量的，樣式同 blue_2）。
		//            第 6 面只剩從魔方往玩家這邊那段；第 7 面從魔方往右走到三角鏡、被反射往玩家這邊；
		//            第 5 面光束從玩家這邊射到箱子上；第 8 面看不到
		LaserPattern green2;
		green2.color = green.color;
		green2.h = green.h;
		green2.add_path("R2_E", {c2_e_green, {3, c2_e_green.u}});
		{
			const Rectangle f = VM.front_wall();
			const double fw = f.x2 - f.x1, fh = f.y2 - f.y1, t = c2_s_green.t;
			const double xa = VM.room_point(t, 0, green.h).x, xb = VM.room_point(t, 1, green.h).x;
			const double u_end = (f.x1 + 0.506 * fw - xa) / (xb - xa); // 圖上光束停在正面牆寬 50.6% 的地方（三角鏡）
			green2.add_path("R2_S", {c2_s_green, {t, u_end}});
			// 往玩家這邊的光束從橫光束的尾端接出來（同 blue_2）
			const Point e = VM.room_point(t, u_end, green.h);
			const double wall_h = VM.room_point(t, u_end, 0).y - VM.room_point(t, u_end, 1).y;
			const double half = green.width / 2 * wall_h / fh;
			green2.add_cone("R2_S", {(e.x - f.x1) / fw, (e.y - f.y1) / fh, half / fw, 0.5, 0.6834, 0.0402});
		}
		green2.add_cone("R2_N", {0.4996, 0.4344, 0.0094, 0.5004, 0.6812, 0.0411});
		VM.add_laser_pattern("green_2", green2);
	}
}

/**
 * @brief 跳出式特寫：魔方陣、三原色圖門、兩顆魔方和電池座。
 * @details 從 build_room_views 拆出來的一段（2026-12-19 整理程式碼），由 build_room_views 依序呼叫，順序不能換
 * （後加的熱點蓋在先加的上面）。
 */
static void
setup_closeups(ViewManager &VM) {
	// 跳出式特寫（見 Closeup.h）：熱點的 zoom 設成這裡的名字，點了就會打開
	//   magic：數字板，把 R1_N 裡 zoom == "magic" 的熱點（櫃子、九格、提示方塊）原樣放大
	//   rubik：魔術方塊和電池座，第 1、2 面不管點哪一個都打開這一張
	//   rubik2：第二顆魔方和牆上電池座，第 6、7 面不管點哪一個都打開這一張
	VM.add_popup("magic", std::make_unique<MagicCloseup>(VM, magic_usb_hole)); // 可以在特寫裡插 USB
	//   rubik 的電池座：拿電池點它，電池放進去，第一顆魔方射出藍色雷射（使用者 2026-12-16 要求）
	//   door_light：貼著三原色圖的門（隔間門背面），點門上的圖打開
	VM.add_popup("door_light", std::make_unique<DoorLightCloseup>(VM));
	PS.holder1_battery.clear();
	PS.holder2_battery[0].clear();
	PS.holder2_battery[1].clear();
	// 把電池拆下來還給物品欄（電池座要能拆卸，使用者 2026-12-18 要求）
	auto give_back = [&VM](std::string &id) {
		const std::string b = id.empty() ? std::string(ItemId::battery) : id;
		id.clear();
		VM.inventory.add(b);
	};
	VM.add_popup("rubik", std::make_unique<RubikCloseup>(VM, [&VM](const std::string &item) {
		if(!ItemId::is_battery(item) || VM.flag(GameFlag::battery1)) return false;
		VM.inventory.remove(item);
		PS.holder1_battery = item;
		VM.set_flag(GameFlag::battery1);
		VM.set_laser("blue_1", true);
		update_blue_pattern(VM); // 門開了就被擋住、鏡子已經貼好就直接是反射的路徑（藍燈一起亮）
		check_laser_box(VM);
		return true;
	}, [&VM, give_back](int) {
		// 拆下電池：藍色雷射關掉、藍燈熄滅
		if(!VM.flag(GameFlag::battery1)) return;
		VM.set_flag(GameFlag::battery1, false);
		for(const char *id : {"blue_1", "blue_2", "blue_3"}) VM.set_laser(id, false);
		PS.laser_box_lit[0] = false;
		give_back(PS.holder1_battery);
	}));
	//   rubik2 的兩格電池座：一次放一顆電池（先左格再右格），放滿兩顆時紅色、綠色雷射同時打開（使用者 2026-12-16 要求）
	VM.add_popup("rubik2", std::make_unique<Rubik2Closeup>(VM, [&VM](const std::string &item) {
		if(!ItemId::is_battery(item)) return false;
		const bool has_left = VM.flag(GameFlag::battery2_left), has_right = VM.flag(GameFlag::battery2_right);
		if(has_left && has_right) return false;
		VM.inventory.remove(item);
		VM.set_flag(has_left ? GameFlag::battery2_right : GameFlag::battery2_left);
		PS.holder2_battery[has_left ? 1 : 0] = item;
		if(!VM.flag(GameFlag::battery2_left) || !VM.flag(GameFlag::battery2_right)) {
			return true;
		}
		VM.set_laser("red_1", true);
		VM.set_laser("green_1", true);
		update_red_pattern(VM);   // 門已經開成 45 度的話直接是 red_2
		update_green_pattern(VM); // 第 7 面已經貼了三角鏡的話直接是 green_2
		check_laser_box(VM);
		return true;
	}, [&VM, give_back](int slot) {
		// 拆下其中一格的電池：紅色、綠色雷射關掉，紅燈、綠燈熄滅
		const char *flag = slot == 0 ? GameFlag::battery2_left : GameFlag::battery2_right;
		if(!VM.flag(flag)) return;
		VM.set_flag(flag, false);
		for(const char *id : {"red_1", "red_2", "green_1", "green_2"}) VM.set_laser(id, false);
		PS.laser_box_lit[1] = PS.laser_box_lit[2] = false;
		give_back(PS.holder2_battery[slot]);
	}));
}

void
build_room_views(ViewManager &VM) {
	const ALLEGRO_COLOR room1 = al_map_rgb(255, 255, 255); // 隔間一：白色
	const ALLEGRO_COLOR room2 = al_map_rgb(255, 255, 255); // 隔間二：白色

	// 關卡進度全部回到初始值（原本這裡和下面各段一個一個設 false，2026-12-19 改成一次重設整個 PuzzleState）
	PS = PuzzleState{};
	// 道具：紅色 USB（隔間一東北角層架最下層）、綠色 USB（隔間二電腦桌上），點了就撿進物品欄（使用者 2026-12-16 要求）
	{
		auto card = make_element_card_item(); // 綠色抽屜裡的卡片（不放在任何視角，從抽屜櫃特寫撿）
		element_card_item = card.get();
		VM.add_item(std::move(card));
		VM.add_popup(ItemId::element_card, std::make_unique<ElementCardCloseup>()); // 物品欄點兩下看卡片特寫
	}

	VM.add_main_views("R1", "Room 1", room1);
	VM.add_main_views("R2", "Room 2", room2);

	// 牆上的編號（使用者 2026-12-18 要求關掉；要再顯示，把 show_wall_numbers 改回 true）
	constexpr bool show_wall_numbers = false;
	if(show_wall_numbers) {
		const char *ids[8] = {"R1_N", "R1_E", "R1_S", "R1_W", "R2_N", "R2_E", "R2_S", "R2_W"};
		for(int i = 0; i < 8; ++i)
			VM.get_view(ids[i])->wall_text = std::to_string(i + 1);
	}

	// 各面的擺設，依序呼叫（順序不能換：後加的熱點蓋在先加的上面）
	setup_doors(VM); // 隔間門（兩面各一扇，背面貼三原色圖）和第 4 面的出口門
	setup_face4_ac_teddy(VM); // 第 4 面：冷氣機、遙控器、冷氣裡掉出來的電池、泰迪熊（剪開掉出藍色 USB）
	setup_wall_decor(VM); // 8 面的壁紙和牆上的背景裝飾（鏡子、畫、沙發），都不能點
	setup_face8_computer_desk(VM); // 第 8 面：電腦桌（螢幕、滑鼠、綠色 USB、插數字鍵盤）
	setup_face7_study_desk(VM); // 第 7 面：書桌、抽屜和剪刀、上方的鏡子和兩片置物板、三角鏡貼紙
	setup_corner_mirrors_and_shelves(VM); // 角落斜放的鏡子、角落的層架、層架上的數字鍵盤
	setup_face1_2_shelf(VM); // 第 1、2 面之間的層架：第一顆魔方和電池座、紅色 USB、308 密碼櫃
	setup_items(VM); // 道具：開局就在物品欄的、藏在各處等著撿的（電池、磁扣、鑰匙、海報、黑方塊、手鏡、灰色 USB、櫃子鑰匙、三角鏡）
	setup_face3_face5_boxes(VM); // 第 3、5 面：牆上的小正方形鏡子、擋在前面的薄箱子、第 3 面抽屜櫃、第 5 面 873 密碼箱和櫃子
	setup_face1_magic_square(VM); // 第 1 面：數字方塊架子和第一關魔方陣櫃子
	setup_face6_7_rubik2(VM); // 第 6、7 面之間的層架：第二顆魔方和牆上的兩格電池座
	setup_lasers(VM); // 雷射的各種路線（pattern），機關改變時切換
	setup_closeups(VM); // 跳出式特寫：魔方陣、三原色圖門、兩顆魔方和電池座

	// 【開發用，之後要刪掉】開局直接把三顆電池裝好、兩個三角鏡貼好（使用者 2026-12-17 要求，方便測雷射）。
	// 改成 false 就回到正常開局。灰色 USB 會先插進魔方陣（5 那格要打開，門背面才貼得了鏡子）。
	constexpr bool dev_preplaced = false;
	if(dev_preplaced) {
		for(const char *b : {ItemId::battery, ItemId::battery2, ItemId::battery3}) VM.inventory.remove(b);
		VM.set_flag(GameFlag::battery1);
		VM.set_flag(GameFlag::battery2_left);
		VM.set_flag(GameFlag::battery2_right);
		VM.set_laser("blue_1", true);
		VM.set_laser("red_1", true);
		VM.set_laser("green_1", true);
		try_magic_usb(VM, ItemId::usb_gray);
		PS.tri_taken[0] = PS.tri_taken[1] = true;
		PS.door5_mirror = ItemId::tri_mirror1; // 第 1 面魔方陣 5 那格的黑色門背面
		update_blue_pattern(VM);
		PS.pad7_mirror = ItemId::tri_mirror2;  // 第 7 面下層置物板上的黑色正方形
		update_green_pattern(VM);
	}

	// 遊戲開始時看的方向
	VM.go_to("R1_N");
}
