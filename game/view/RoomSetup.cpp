#include "ViewManager.h"
#include <allegro5/allegro.h>

/**
 * @file RoomSetup.cpp
 * @brief 所有房間的視角和熱點都在這裡設定。
 * @details
 * - 主要視角的 id 格式：<隔間>_<方位>，例如 R1_N（隔間一朝北）。
 * - 特寫視角的 id 格式：<所在視角>_<物件>，例如 R1_N_box1。
 * - 熱點座標是視窗座標（1280 x 720，在 data/DataCenter.cpp 設定）。換上真正的背景圖後，按 F1 打開除錯模式，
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

	// 隔間門（不顯示文字，3 號門 #5CADAD、5 號門 #BBFFFF）：隔間一南牆(3)的最左邊 <-> 隔間二北牆(5)的最右邊（箭頭會蓋在門上，點箭頭優先轉向）
	Hotspot door1 = make_hotspot(0, 200, 160, 640, "", "R2_N");
	door1.has_color = true;
	door1.color = al_map_rgb(0x5C, 0xAD, 0xAD); // #5CADAD
	VM.add_hotspot("R1_S", door1);
	Hotspot door2 = make_hotspot(1120, 200, 1280, 640, "", "R1_S");
	door2.has_color = true;
	door2.color = al_map_rgb(0xBB, 0xFF, 0xFF); // #BBFFFF
	VM.add_hotspot("R2_N", door2);

	// 遊戲開始時看的方向
	VM.go_to("R1_N");
}
