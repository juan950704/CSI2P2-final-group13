#include "ViewManager.h"
#include <memory>
#include <allegro5/allegro.h>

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

static Hotspot
make_hotspot(int x1, int y1, int x2, int y2, const std::string &label, const std::string &target) {
	Hotspot h;
	h.area = Rectangle(x1, y1, x2, y2);
	h.label = label;
	h.target = target;
	return h;
}

void
build_room_views(ViewManager &VM) {
	const ALLEGRO_COLOR room1 = al_map_rgb(255, 255, 255); // 隔間一：白色
	const ALLEGRO_COLOR room2 = al_map_rgb(255, 255, 255); // 隔間二：白色

	VM.add_main_views("R1", "Room 1", room1);
	VM.add_main_views("R2", "Room 2", room2);

	// 牆上的編號
	const char *ids[8] = {"R1_N", "R1_E", "R1_S", "R1_W", "R2_N", "R2_E", "R2_S", "R2_W"};
	for(int i = 0; i < 8; ++i)
		VM.get_view(ids[i])->wall_text = std::to_string(i + 1);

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
	VM.add_hotspot("R1_S", door1);
	VM.add_hotspot("R1_E", VM.make_side_door(false, door1_color, "R2_N"));
	Hotspot door2 = make_hotspot(0, 0, 0, 0, "", "R1_S");
	door2.area = VM.front_door_area(815, 975); // 高度是牆高的 2/3
	door2.has_color = true;
	door2.color = mirror_color;
	VM.add_hotspot("R2_N", door2);
	VM.add_hotspot("R2_E", VM.make_side_door(true, mirror_color, "R1_S"));

	// 出口門：還沒做開門的條件，先鎖著
	Hotspot exit_door = make_hotspot(0, 0, 0, 0, "", "");
	exit_door.area = VM.front_door_area(85, 245); // 高度是牆高的 2/3
	exit_door.has_color = true;
	exit_door.color = mirror_color;
	exit_door.on_click = [&VM]() { VM.show_message("It's locked."); };
	VM.add_hotspot("R1_W", exit_door);
	Hotspot exit_side = VM.make_side_door(false, mirror_color, "");
	exit_side.on_click = exit_door.on_click;
	VM.add_hotspot("R1_S", exit_side);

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

	// 機關：第 1、2 面牆之間（隔間一東北角）層架的第二層，放著魔術方塊和旁邊的電池座（放一顆電池）
	// 東北角 = 朝北(R1_N)的右邊層架 = 朝東(R1_E)的左邊層架，兩個視角都要放熱點
	VM.get_view("R1_N")->rubik_right = 1;
	VM.get_view("R1_E")->rubik_left = 1;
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

	// 小正方形鏡子：掛在正面牆上，中心在正中間的垂直線和從上數第二條等高線（層架第二層木板）交叉的地方，邊長 72
	// center_square()：算出這個位置（第一關魔方陣的中間格也用同一個位置和大小）
	const double square_half = 36; // 邊長 72
	auto center_square = [&VM, square_half]() {
		Rectangle f = VM.front_wall();
		const double wall_h = f.y2 - f.y1;
		const double shelf_h = 2.0 / 3.0;                            // 層架高度（牆高的 2/3）
		const double gap = (shelf_h - 0.03) / 4;                     // 兩層木板之間的高度（佔牆高）
		const double h = 0.03 + gap * 3;                             // 從上數第二層木板的高度
		const double cx = (f.x1 + f.x2) / 2, cy = f.y2 - h * wall_h;
		return Rectangle(cx - square_half, cy - square_half, cx + square_half, cy + square_half);
	};
	auto square_mirror = [&VM, mirror_color, center_square](const std::string &view) {
		Hotspot m = make_hotspot(0, 0, 0, 0, "", "");
		m.area = center_square();
		m.has_color = true;
		m.color = mirror_color;
		VM.add_hotspot(view, m);
	};
	square_mirror("R1_S");
	square_mirror("R2_N");

	// 第一關：機關 1 的魔方陣，在第 1 面牆（R1_N）。一整個立體的薄櫃子（看得到頂面和兩側），正面用門縫分成 3x3 格；
	// 中間那格（5）的位置和大小跟第 3、5 面牆的小正方形鏡子一樣
	// 格子上的字還是 proposal 示意圖的暫定內容，等決定正確盤面再改
	{
		const char *cells[9] = {"4", "C", "2",
		                        "1", "5", "A",
		                        "8", "3", "B"};
		const double step = square_half * 2;                         // 每格邊長 72，格子之間只有門縫
		const double frame = 12;                                     // 櫃子外框的寬度
		const Rectangle mid = center_square();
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
	}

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

	// 跳出式特寫（見 Closeup.h）：熱點的 zoom 設成這裡的名字，點了就會打開
	//   magic：數字板，把 R1_N 裡 zoom == "magic" 的熱點（櫃子、九格、提示方塊）原樣放大
	//   rubik：魔術方塊和電池座，第 1、2 面不管點哪一個都打開這一張
	//   rubik2：第二顆魔方和牆上電池座，第 6、7 面不管點哪一個都打開這一張
	VM.add_popup("magic", std::make_unique<HotspotGroupCloseup>(VM, "R1_N", "magic"));
	VM.add_popup("rubik", std::make_unique<RubikCloseup>());
	VM.add_popup("rubik2", std::make_unique<Rubik2Closeup>());

	// 遊戲開始時看的方向
	VM.go_to("R1_N");
}
