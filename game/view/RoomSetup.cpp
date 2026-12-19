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

static Hotspot
make_hotspot(int x1, int y1, int x2, int y2, const std::string &label, const std::string &target) {
	Hotspot h;
	h.area = Rectangle(x1, y1, x2, y2);
	h.label = label;
	h.target = target;
	return h;
}

// 冷氣機底下的出風口是不是打開的（一開始關著）= 冷氣開了沒：遙控器兩顆電池都裝好、在第 4 面按電源鍵就開（使用者 2026-12-18 要求）
static bool ac_vent_open = false;
// 冷氣裡藏的電池（使用者 2026-12-18 要求：開局那顆電池改放在冷氣裡，冷氣打開就自由落下掉在泰迪熊上）
// 0 = 還在冷氣裡；1 = 冷氣開了、等特寫關掉再開始掉；2 = 正在掉（ac_battery_fall_start 起算）；3 = 躺在泰迪熊頭上；4 = 撿走了
static int ac_battery_state = 0;
static double ac_battery_fall_start = 0;

/**
 * @brief 壁掛式分離式冷氣機（照使用者給的參考照片，沒有背景圖時的佔位畫法），塞在 a 這個範圍裡。
 * @details 冷氣掛得比眼睛高，所以除了白色的正面，還看得到底下那一面；出風口關著時導風板整片蓋住，打開時看得到裡面黑色的開口（ac_vent_open）。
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
	if(ac_vent_open) {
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
	al_draw_filled_rectangle(x2 - 22, yb + 3, x2 - 13, vy2 - 1, ac_vent_open ? al_map_rgb(70, 220, 110) : al_map_rgb(200, 200, 198));
	if(ac_vent_open)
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
// 用剪刀點泰迪熊（使用者 2026-12-18 要求）：熊被剪開了沒（眼睛變叉叉、肚子跑出棉花）、掉出來的藍色 USB 撿走了沒
static bool teddy_cut = false, teddy_usb_taken = false;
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
	if(teddy_cut) { // 剪開後肚子前面破一個洞，跑出一團白色棉花（先畫兩倍粗的外框再填色，只留外面一圈輪廓）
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
		if(teddy_cut) { // 剪開後眼睛變成叉叉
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
	if(!cache || cw != w || ch != h || cut != teddy_cut) {
		cut = teddy_cut;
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
static bool shelf_cube_taken[10] = {}; // 架子特寫裡點了就收進物品欄（使用者 2026-12-18 要求）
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
			if(c.level != i || shelf_cube_taken[k]) continue; // 撿走的不畫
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

// 桌上的綠色 USB 被撿走了沒（撿走後桌上就不畫它）
static bool green_usb_taken = false;
static bool desk_screen_awake = false; // 電腦桌特寫裡點過滑鼠，螢幕亮起來（一開始全黑）
static bool keypad_plugged = false; // 數字鍵盤已經插到電腦上（放在電腦桌上）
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
	if(!green_usb_taken) {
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
	if(keypad_plugged) {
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
static bool study_drawer_open[2] = {false, false};
static bool scissors_taken = false;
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
		if(!study_drawer_open[k]) { al_draw_filled_circle(cx, cy, 3.5f, al_map_rgb(70, 50, 35)); continue; }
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
		if(k == 1 && !scissors_taken) {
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
// 排出 873 箱子就打開。一開始全暗
static int box_segs[3] = {0, 0, 0};
static bool box_open = false;
static bool box_inner_open = false; // 箱子打開後，裡面那扇有把手的內門開了沒（開了露出後面的鏡子）
// 灰色 USB 放在第 5 面 873 密碼箱裡（使用者 2026-12-18 要求）：箱子打開後躺在門框裡的左下角，在特寫裡點來撿
static bool box_usb_taken = false;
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
	if(display && box_open) {
		// 打開了（使用者 2026-12-16 要求）：正面的門以上緣為軸往上翻到後面（看起來很扁），不會擋到箱子高度的雷射光。
		// 門框裡面是一扇有把手的內門；內門打開後裡面是空的，看得到後面的鏡子（不畫，讓房間的鏡子露出來）
		const float fh = (y2 - y1) * 0.45f;
		draw_quad({x1 + in, y1 - d, x2 - in, y1 - d, x2 - in - 3 * k, y1 - d - fh, x1 + in + 3 * k, y1 - d - fh},
			al_map_rgb(78, 82, 90), edge, 1.5f * k); // 翻上去的門（看到的是門的內側）
		if(!box_inner_open) {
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
		if(!box_usb_taken) draw_usb_icon(box_usb_rect(a, k), al_map_rgb(200, 200, 205), al_map_rgb(110, 110, 118)); // 箱子裡的灰色 USB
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
		for(int i = 0; i < 3; ++i) draw_seven_segment(box_digit_rect(a, k, i), box_segs[i], box_digit_color(i));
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
static bool laser_box_open = false;  // 三顆燈都亮了，雷射箱打開（proposal 關卡五：機關二打開拿到感應磁扣）
static bool key_card_taken = false;  // 箱子裡的卡片拿走了沒

// 卡片（使用者 2026-12-17 草圖 IMG_0208，取代原本的感應磁扣）：橫的白卡，正面紅 N、藍 o、綠 . 再一團黑色，
// 背面上緣一條黑色磁條、中間灰色的 15。r 是卡片外框，back = true 畫背面。定義在 draw_scaled_text 後面
static void draw_key_card(const Rectangle &r, bool back);
static void draw_black_cube(float cx, float cy, float s); // 定義在魔方陣 B 格那段
static void draw_exit_star(float cx, float cy, float r); // 定義在出口門那段
static void draw_mirror_painted_strokes(float gx1, float gy1, float gx2, float gy2); // 定義在出口門那段

// 雷射電池座裡裝的是哪一顆電池（拆下來時還給物品欄；使用者 2026-12-18 要求電池座要能拆卸）：第一顆魔方一格、第二顆魔方左右兩格
static std::string holder1_battery, holder2_battery[2];
static bool laser_box_lit[3] = {false, false, false}; // 雷射箱頂面藍、紅、綠三顆燈亮了沒（藍色：三角鏡貼上、雷射換成 blue_2 時亮，使用者 2026-12-17）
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
		const ALLEGRO_COLOR body = laser_box_lit[i] ? lit[i] : lamp[i];
		if(laser_box_lit[i]) al_draw_filled_circle(lx, ly - lh * 0.55f, lh * 0.95f, glow[i]);
		al_draw_filled_rectangle(lx - lr - 2, ly - 2, lx + lr + 2, ly + 2, al_map_rgb(60, 62, 68)); // 底座
		al_draw_filled_rectangle(lx - lr, ly - 2 - (lh - lr), lx + lr, ly - 2, body);                 // 燈罩
		al_draw_filled_pieslice(lx, ly - 2 - (lh - lr), lr, ALLEGRO_PI, ALLEGRO_PI, body);           // 圓頂
		al_draw_line(lx - lr * 0.4f, ly - lh + 1, lx - lr * 0.4f, ly - 4, al_map_rgba(220, 220, 220, 200), 1.5f); // 反光
		al_draw_rectangle(lx - lr - 2, ly - 2, lx + lr + 2, ly + 2, edge, 1);
	}
	if(!laser_box_open) return;
	// 打開了：正面那片門以下緣為軸往前翻下來，裡面是深色的空間，放著一張卡片
	const float h = y2 - y1, in = 4;
	al_draw_filled_rectangle(x1 + in, y1 + in, x2 - in, y2, al_map_rgb(28, 30, 34));
	draw_quad({x1 + in, y1 + in, x2 - in, y1 + in, x2 - in - 6, y1 + in + 6, x1 + in + 6, y1 + in + 6}, al_map_rgb(45, 48, 54), edge, 0); // 裡面的頂
	draw_quad({x1 + in + 6, y2 - 8, x2 - in - 6, y2 - 8, x2 - in, y2, x1 + in, y2}, al_map_rgb(60, 63, 70), edge, 0);             // 裡面的底
	if(!key_card_taken) {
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
	if(laser_box_open || !laser_box_lit[0] || !laser_box_lit[1] || !laser_box_lit[2]) return;
	laser_box_open = true;
	// 雷射相關不顯示文字（使用者 2026-12-18 要求）
}
static void draw_box_digits(const Rectangle &a) { draw_box_scaled(a, 1, true); } // 第 5 面的箱子（有電子數字）

/**
 * @brief 上鎖的櫃子（照使用者 2026-12-16 的草圖，後來要求寬一點、自然一點）：正面 = a，
 * 上面看得到頂面（箱子就放在上面），兩扇門，右邊那扇靠中間有一個鎖孔，底下一條踢腳板。
 */
// 第 7 面下層置物板上的藍色貼紙（原本是黑色正方形）貼了哪個三角鏡（空字串 = 還沒貼）
static std::string pad7_mirror;

// 綠色雷射開著時，第 7 面貼了三角鏡就用 green_2（被鏡子反射），沒貼用 green_1；
// green_2 而且第 5 面箱子的內門（藏著鏡子）打開了，第 3 面雷射箱的綠燈亮（使用者 2026-12-17 要求）
static void
update_green_pattern(ViewManager &VM) {
	if(!VM.laser_on("green_1") && !VM.laser_on("green_2")) return;
	const bool g2 = !pad7_mirror.empty();
	VM.set_laser("green_1", !g2);
	VM.set_laser("green_2", g2);
	laser_box_lit[2] = g2 && box_inner_open;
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
	if(pad7_mirror.empty()) return;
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

// 第 5 面櫃子的兩扇門（使用者 2026-12-18 要求）：插入櫃子鑰匙後只有右門彈開，再點左門左門才開
static bool cabinet5_right_open = false;
static bool cabinet5_left_open = false;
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
	if(cabinet5_right_open || cabinet5_left_open) {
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
	if(!cabinet5_left_open) {
		al_draw_filled_rectangle(ix1, dy1, mid - 1.5f, dy2, door);
		al_draw_rectangle(ix1 + 2, dy1 + 2, mid - 1.5f, dy2 - 2, edge, 1.5f);
	}
	if(!cabinet5_right_open) {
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
	if(cabinet5_left_open) open_door(x1 - 3, -1);
	if(cabinet5_right_open) open_door(x2 + 3, +1);
}

// 第 3 面抽屜櫃：三個抽屜（0 紅、1 藍、2 綠）打開了沒；拿對應顏色的 USB 點抽屜就會打開（使用者 2026-12-16 要求）
static bool drawer_open[3] = {false, false, false};
static const char *const drawer_usb[3] = {"usb_red", "usb_blue", "usb_green"}; // 每個抽屜要用的 USB（藍色 USB 藏在泰迪熊肚子裡，用剪刀剪開才拿得到）
// 藍色抽屜裡躺著遙控器那顆電池（Battery 4，使用者 2026-12-18 要求），拿走了沒
static bool drawer_battery_taken = false;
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
		if(drawer_open[k]) {
			// 打開的門（照使用者 2026-12-16 的開法草圖）：鉸鏈在右邊，門片往右、往玩家這邊轉開。
			// 原本的位置變成櫃子裡面（空的）：深色的洞、後面的木板和底板
			al_draw_filled_rectangle(fx1, fy1, fx2, fy2, al_map_rgb(30, 22, 15));
			const float bi = 12;                                                                       // 裡面往後縮的距離
			al_draw_filled_rectangle(fx1 + bi, fy1 + bi * 0.6f, fx2 - bi, fy2 - bi, al_map_rgb(120, 82, 50)); // 後面的木板
			draw_quad({fx1 + bi, fy2 - bi, fx2 - bi, fy2 - bi, fx2, fy2, fx1, fy2}, al_map_rgb(165, 115, 72), al_map_rgb(60, 40, 22), 1); // 底板
			draw_quad({fx1, fy1, fx1 + bi, fy1 + bi * 0.6f, fx1 + bi, fy2 - bi, fx1, fy2}, al_map_rgb(95, 62, 36), al_map_rgb(60, 40, 22), 1); // 左側板
			if(k == 0) draw_lock_box(a); // 紅色抽屜裡放著密碼箱
			if(k == 2 && element_card_item && !element_card_item->taken()) draw_element_card(element_card_area(a)); // 綠色抽屜裡放著卡片
			if(k == 1 && !drawer_battery_taken) draw_drawer_battery(drawer_battery_area(a));                    // 藍色抽屜裡躺著一顆電池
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
static int lock_digits[4] = {0, 0, 0, 0};
static const int lock_code[4] = {7, 6, 9, 8};
static bool lock_open = false;
static bool lock_mirror_taken = false; // 密碼箱裡的鏡子撿走了沒（使用者 2026-12-18 要求鏡子放進第一關的箱子）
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
	if(lock_open) {
		// 打開了（使用者 2026-12-16 要求從側面開）：正面那片像門一樣，鉸鏈在右邊、往右往玩家這邊轉開；
		// 原本正面的位置看得到箱子裡面（空的）：深色的洞、後面的板子、底板、左側板
		const float bi = std::min<float>(8, (y2 - y1) * 0.18f);
		al_draw_filled_rectangle(x1, y1, x2, y2, al_map_rgb(30, 31, 34));
		al_draw_filled_rectangle(x1 + bi, y1 + bi * 0.6f, x2 - bi, y2 - bi, al_map_rgb(95, 97, 102));                // 後面的板子
		draw_quad({x1 + bi, y2 - bi, x2 - bi, y2 - bi, x2, y2, x1, y2}, al_map_rgb(130, 132, 138), edge, 1);          // 底板
		draw_quad({x1, y1, x1 + bi, y1 + bi * 0.6f, x1 + bi, y2 - bi, x1, y2}, al_map_rgb(75, 77, 82), edge, 1);       // 左側板
		al_draw_rectangle(x1, y1, x2, y2, edge, 1.5f);
		if(!lock_mirror_taken) {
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
		const char digit[2] = {static_cast<char>('0' + lock_digits[col]), 0};
		draw_scaled_text(cx, (W.y1 + W.y2) / 2, rh * 0.85f, ink, digit);
	}
}

// 點 p（場景座標）落在哪一欄的上 / 下箭頭：改數字並回傳 true；轉到 7698 時箱子打開（打開後就不能再轉）
static bool
click_lock_box(ViewManager &VM, const Rectangle &cabinet, const Point &p) {
	if(lock_open) return false;
	const Rectangle b = lock_box_area(cabinet);
	for(int col = 0; col < 4; ++col) {
		Rectangle L, U, D, W;
		lock_column(b, col, L, U, W, D);
		if(p.overlap(U)) lock_digits[col] = (lock_digits[col] + 1) % 10;
		else if(p.overlap(D)) lock_digits[col] = (lock_digits[col] + 9) % 10;
		else continue;
		if(std::equal(lock_digits, lock_digits + 4, lock_code)) {
			lock_open = true;
		}
		return true;
	}
	return false;
}

// 拿著 item 點第 k 個抽屜：顏色對了就打開抽屜，USB 插在抽屜上（從物品欄拿掉），回傳 true；不對回傳 false
static bool
try_open_drawer(ViewManager &VM, int k, const std::string &item) {
	if(k < 0 || drawer_open[k] || item != drawer_usb[k]) return false;
	drawer_open[k] = true;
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
		if(drawer_open[2] && element_card_item && !element_card_item->taken() && q.overlap(element_card_area(cabinet))) {
			element_card_item->pick_up(vm);  // 撿起綠色抽屜裡的卡片，順便打開卡片特寫
			vm.open_popup(ItemId::element_card);
			return false;
		}
		if(drawer_open[1] && !drawer_battery_taken && q.overlap(drawer_battery_area(cabinet))) {
			drawer_battery_taken = true; // 撿起藍色抽屜裡的電池
			vm.inventory.add(ItemId::battery4);
			return false;
		}
		if(drawer_open[0] && lock_open && !lock_mirror_taken && q.overlap(lock_mirror_area(lock_box_area(cabinet)))) {
			lock_mirror_taken = true; // 撿起密碼箱裡的鏡子
			vm.inventory.add(ItemId::hand_mirror);
			return false;
		}
		if(drawer_open[0]) click_lock_box(vm, cabinet, q);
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

// 第 5 面箱子的特寫：放大畫箱子，點七段數字的每一段亮暗切換，三個數字排成 873 箱子就打開（使用者 2026-12-16 要求）
class DigitBoxCloseup : public Closeup
{
public:
	DigitBoxCloseup(ViewManager &vm, const Rectangle &room_box) : vm(vm), room_box(room_box) {}
	bool on_click(const Point &m) override {
		if(!m.overlap(panel())) return true;
		const Rectangle b = big_box();
		const float k = scale();
		if(box_open) {
			// 點箱子裡的灰色 USB：撿進物品欄
			const Rectangle ur = box_usb_rect(b, k);
			if(!box_usb_taken && box_usb_item && m.x >= ur.x1 && m.x <= ur.x2 && m.y >= ur.y1 && m.y <= ur.y2) {
				box_usb_item->pick_up(vm);
				return false;
			}
			// 點內門的把手：內門打開，露出後面的鏡子
			const Rectangle hr = box_handle_rect(b, k);
			if(!box_inner_open && m.x >= hr.x1 - 6 && m.x <= hr.x2 + 6 && m.y >= hr.y1 - 6 && m.y <= hr.y2 + 6) {
				box_inner_open = true;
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
				box_segs[i] ^= 1 << sg;
				// 8 = 七段全亮、7 = 上 + 左上 + 右上 + 右下（左上一定要亮，使用者要求）、3 = 上 + 右上 + 右下 + 下 + 中間
				if(box_segs[0] == 0x7F && box_segs[1] == 0x27 && box_segs[2] == 0x4F) {
					box_open = true;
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
		if(box_open && box_inner_open && vm.laser_on("green_2")) {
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
		else if(keypad_plugged && q.overlap(keypad_area)) vm.open_popup("keypad"); // 點數字鍵盤：打開鍵盤特寫
		else if(q.overlap(mouse_area)) desk_screen_awake = true;                    // 點滑鼠：螢幕亮起來（使用者 2026-12-17 要求）
		return false;
	}
	// 拿著數字鍵盤點電腦桌特寫：插上電腦，鍵盤放到桌上
	bool on_use(const Point &, const std::string &item_id) override {
		if(item_id != ItemId::keypad || keypad_plugged) return false;
		vm.inventory.remove(item_id);
		keypad_plugged = true;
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
		else if(desk_screen_awake) draw_desk_screen_on(screen);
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

// ---------------------------------------------------------------------------
// 可以撿的道具（都繼承 PickupItem，見 Item.h）
// ---------------------------------------------------------------------------

/**
 * @brief USB（紅、綠…）：房間裡的樣子由層架或電腦桌畫，這裡只負責物品欄圖示和撿起來之後讓房間不要再畫它。
 */
class UsbItem : public PickupItem
{
public:
	UsbItem(const std::string &id, const std::string &name, ALLEGRO_COLOR head, ALLEGRO_COLOR head_dark,
		std::function<void(ViewManager &)> hide)
		: PickupItem(id, name, head), head(head), head_dark(head_dark), hide(hide) {}
	void draw_icon(const Rectangle &r) const override { draw_usb_icon(r, head, head_dark); }
protected:
	void on_picked_up(ViewManager &vm) override { if(hide) hide(vm); }
private:
	ALLEGRO_COLOR head, head_dark;
	std::function<void(ViewManager &)> hide; // 讓房間不要再畫這個 USB
};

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
class KeyCardItem : public PickupItem
{
public:
	KeyCardItem() : PickupItem(ItemId::key_card, "Card", al_map_rgb(200, 200, 205)) {}
	void draw_icon(const Rectangle &r) const override {
		const double w = (r.x2 - r.x1) * 0.85, h = w / 1.6, cx = (r.x1 + r.x2) / 2, cy = (r.y1 + r.y2) / 2;
		draw_key_card(Rectangle(cx - w / 2, cy - h / 2, cx + w / 2, cy + h / 2), false);
	}
};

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

// 遙控器背面的電池蓋打開了沒、裡面的電池拿走了沒（使用者 2026-12-18 要求）
static bool remote_cover_open = false;
// 遙控器電池座的凹槽裝了哪顆電池（空字串 = 空的）。2026-12-18 使用者要求從兩個孔改成一個孔
static std::string remote_slot = "";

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
			if(!remote_slot.empty() && vm.current_id() == "R1_W") {
				ac_vent_open = !ac_vent_open;
				if(ac_vent_open && ac_battery_state == 0) ac_battery_state = 1; // 冷氣裡的電池要掉下來了
				if(ac_vent_open) vm.show_message("The air conditioner is on."); // 遙控器只留這一句（使用者 2026-12-18 要求）
			}
			return false;
		}
		if(back && !remote_cover_open && cover.overlap(q)) {
			remote_cover_open = true;
			return false;
		}
		if(back && remote_cover_open) {
			// 點有電池的凹槽：拿出電池放進物品欄
			if(!remote_slot.empty() && slot.overlap(q)) {
				vm.inventory.add(remote_slot);
				remote_slot.clear();
				return false;
			}
			if(cover.overlap(q)) {
				// 點電池座的其他地方（空的凹槽、邊框）：把電池蓋蓋回去
				remote_cover_open = false;
				return false;
			}
		}
		back = !back;
		return false;
	}
	// 拿著電池點空的凹槽：裝進去
	bool on_use(const Point &m, const std::string &item) override {
		const Rectangle q(m.x, m.y, m.x, m.y);
		if(!back || !remote_cover_open || !ItemId::is_battery(item)) return false;
		if(remote_slot.empty() && slot.overlap(q)) {
			vm.inventory.remove(item);
			remote_slot = item;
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
			if(!remote_cover_open) {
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
				if(!remote_slot.empty()) {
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
class ScissorsItem : public PickupItem
{
public:
	ScissorsItem() : PickupItem(ItemId::scissors, "", al_map_rgb(210, 45, 45)) {}
	void draw_icon(const Rectangle &r) const override {
		const float w = (r.x2 - r.x1) * 0.8f, h = w * 0.42f, cx = (r.x1 + r.x2) / 2, cy = (r.y1 + r.y2) / 2;
		draw_scissors(Rectangle(cx - w / 2, cy - h / 2, cx + w / 2, cy + h / 2));
	}
};

// 純黑方塊（使用者 2026-12-18 要求）：魔方陣 B 格裡撿的，物品欄不顯示名稱
class BlackCubeItem : public PickupItem
{
public:
	BlackCubeItem() : PickupItem(ItemId::black_cube, "", al_map_rgb(0, 0, 0)) {}
	void draw_icon(const Rectangle &r) const override { draw_black_cube((r.x1 + r.x2) / 2, (r.y1 + r.y2) / 2, (r.x2 - r.x1) * 0.45f); }
};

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

class HandMirrorItem : public PickupItem
{
public:
	HandMirrorItem() : PickupItem(ItemId::hand_mirror, "Mirror", al_map_rgb(236, 255, 255)) {}
	void draw_icon(const Rectangle &r) const override { draw_hand_mirror((r.x1 + r.x2) / 2, (r.y1 + r.y2) / 2, (r.x2 - r.x1) * 0.86f); }
};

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
			shelf_cube_taken[k] = false;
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
class NumCubeItem : public PickupItem
{
public:
	explicit NumCubeItem(int digit) : PickupItem(shelf_cube_id(digit), "", al_map_rgb(150, 200, 250)), digit(digit) {}
	void draw_icon(const Rectangle &r) const override { draw_num_cube_icon((r.x1 + r.x2) / 2, (r.y1 + r.y2) / 2, (r.x2 - r.x1) * 0.55f, digit); }
private:
	int digit;
};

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
			if(shelf_cube_taken[k] || !rp.overlap(shelf_cube_rect(R, k))) continue;
			shelf_cube_taken[k] = true;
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

class DoorKeyItem : public PickupItem
{
public:
	DoorKeyItem() : DoorKeyItem(ItemId::door_key, "Key", al_map_rgb(215, 178, 72), al_map_rgb(130, 100, 35)) {}
	// 其他鑰匙（例如第 5 面櫃子的鑰匙）用同一個樣子、不同顏色
	DoorKeyItem(const std::string &id, const std::string &name, ALLEGRO_COLOR gold, ALLEGRO_COLOR dark)
		: PickupItem(id, name, gold), gold(gold), dark(dark) {}
	void draw_icon(const Rectangle &r) const override { draw_key_shape(r, gold, dark); }
private:
	ALLEGRO_COLOR gold, dark;
};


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
class TriangleMirrorItem : public PickupItem
{
public:
	TriangleMirrorItem(const std::string &id, const std::string &name) : PickupItem(id, name, al_map_rgb(110, 170, 240)) {}
	void draw_icon(const Rectangle &r) const override { draw_tri_prism(r); }
};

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
	laser_box_lit[1] = half;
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
class KeypadItem : public PickupItem
{
public:
	KeypadItem() : PickupItem(ItemId::keypad, "Keypad", al_map_rgb(25, 25, 28)) {}
protected:
	// 撿走後兩個視角的層架都不畫鍵盤
	void on_picked_up(ViewManager &vm) override { vm.get_view("R2_E")->keypad_right = false; vm.get_view("R2_S")->keypad_left = false; }
public:
	void draw_icon(const Rectangle &r) const override {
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
	}
};

// 元素卡片（綠色抽屜裡）：物品欄圖示畫縮小的卡片
class ElementCardItem : public PickupItem
{
public:
	ElementCardItem() : PickupItem(ItemId::element_card, "Element Card", al_map_rgb(250, 248, 238)) {}
	void draw_icon(const Rectangle &r) const override {
		const double w = (r.x2 - r.x1) * 0.85, h = w / 1.6, cx = (r.x1 + r.x2) / 2, cy = (r.y1 + r.y2) / 2;
		draw_element_card(Rectangle(cx - w / 2, cy - h / 2, cx + w / 2, cy + h / 2));
	}
};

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

class ColorPosterItem : public PickupItem
{
public:
	ColorPosterItem() : PickupItem(ItemId::color_poster, "Color Poster", al_map_rgb(0xC8, 0xA2, 0x7A)) {}
	void draw_icon(const Rectangle &r) const override {
		const double h = (r.y2 - r.y1) * 0.8, w = h * 0.6, cx = (r.x1 + r.x2) / 2, cy = (r.y1 + r.y2) / 2;
		const float x1 = cx - w / 2, y1 = cy - h / 2, x2 = cx + w / 2, y2 = cy + h / 2;
		al_draw_filled_rectangle(x1, y1, x2, y2, al_map_rgb(0xC8, 0xA2, 0x7A));
		ALLEGRO_BITMAP *img = ImageCenter::get_instance()->get(door_light_path);
		if(img) {
			const float iw = al_get_bitmap_width(img), ih = al_get_bitmap_height(img), dh = w * ih / iw;
			al_draw_scaled_bitmap(img, 0, 0, iw, ih, x1, cy - dh / 2, w, dh, 0);
		}
		al_draw_rectangle(x1, y1, x2, y2, door_edge_color(al_map_rgb(0xC8, 0xA2, 0x7A)), 1.5);
	}
};

// 貼著三原色圖的門的特寫：放大畫一扇鏡子色的門，中間貼三原色圖（使用者 2026-12-16 要求「可以特寫貼著三色圖的門」）
// ---------------------------------------------------------------------------
// 第一關魔方陣櫃子：C 那格正上方的外框上有一個 USB 孔（使用者 2026-12-17 要求），
// 插上灰色 USB 後，中間那格（5）的小門往左打開（鉸鏈在左邊），裡面目前是空的
// ---------------------------------------------------------------------------
static bool magic_usb_in = false;   // 灰色 USB 插上了沒
static bool magic5_open = false;    // 中間那格（5）打開了沒
// 5 那格小門打開的樣子（使用者 2026-12-18 要求）：開大約 95 度（只比 90 度多一點），所以畫面上門板很窄；
// 上緣幾乎水平（只往上一點點），下緣照舊往下長
static constexpr float magic5_door_w = 0.11f, magic5_door_top_grow = 0.02f, magic5_door_bottom_grow = 0.14f;
static Rectangle magic5_area;        // 中間那格的範圍（build_room_views 裡設定）
static Rectangle magic_usb_hole;     // USB 孔的範圍（build_room_views 裡設定）
static std::string door5_mirror;       // 貼在 5 那格門背面的三角鏡（空字串 = 還沒貼）
static bool tri_taken[2] = {false, false}; // 5 那格裡的兩個三角鏡被撿走了沒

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
	if(magic_usb_in) {
		// 插著的灰色 USB：從正面看是比孔大一點的灰色塊（USB 的屁股朝玩家）
		al_draw_filled_rounded_rectangle(ux1 - 3, uy1 - 3, ux2 + 3, uy2 + 3, 2, 2, al_map_rgb(200, 200, 205));
		al_draw_rounded_rectangle(ux1 - 3, uy1 - 3, ux2 + 3, uy2 + 3, 2, 2, al_map_rgb(110, 110, 118), 1.2f);
		al_draw_line(ux1, (uy1 + uy2) / 2, ux2, (uy1 + uy2) / 2, al_map_rgb(150, 150, 158), 1);
	}
}

// 中間那格打開了：格子變成深色的空洞（有內側板），小門以左邊為軸往玩家、往左轉開（畫成左邊一片斜的窄門板）
static void
draw_magic5_open(const Rectangle &) {
	if(!magic5_open) return;
	const float x1 = magic5_area.x1, y1 = magic5_area.y1, x2 = magic5_area.x2, y2 = magic5_area.y2;
	const ALLEGRO_COLOR edge = al_map_rgb(90, 90, 96);
	al_draw_filled_rectangle(x1, y1, x2, y2, al_map_rgb(40, 40, 44));
	const float bi = 10; // 裡面往後縮
	al_draw_filled_rectangle(x1 + bi, y1 + bi * 0.6f, x2 - bi, y2 - bi, al_map_rgb(70, 70, 76));                          // 後板
	draw_quad({x1 + bi, y2 - bi, x2 - bi, y2 - bi, x2, y2, x1, y2}, al_map_rgb(110, 110, 116), edge, 1);                 // 底板
	draw_quad({x2 - bi, y1 + bi * 0.6f, x2, y1, x2, y2, x2 - bi, y2 - bi}, al_map_rgb(55, 55, 60), edge, 1);            // 右側板
	al_draw_rectangle(x1, y1, x2, y2, edge, 1.5f);
	if(!tri_taken[0] && !tri_taken[1]) draw_tri_pair();                     // 兩個三角鏡斜邊靠斜邊併成一根方柱（使用者 2026-12-17 擺法圖）
	else if(!tri_taken[0] || !tri_taken[1]) draw_tri_prism(tri_mirror_rect()); // 只剩一個：單獨站在中間
	// 小門：鉸鏈在左邊（x1），另一邊轉到左邊、靠近玩家所以高一點
	const float open_w = (x2 - x1) * magic5_door_w, grow_t = (y2 - y1) * magic5_door_top_grow, grow = (y2 - y1) * magic5_door_bottom_grow;
	draw_quad({x1, y1, x1 - open_w, y1 - grow_t, x1 - open_w, y2 + grow, x1, y2}, al_map_rgb(24, 24, 28), edge, 1.5f); // 門背面黑色（使用者 2026-12-17 要求）
	draw_quad({x1 - open_w - 3, y1 - grow_t + 1, x1 - open_w, y1 - grow_t, x1 - open_w, y2 + grow, x1 - open_w - 3, y2 + grow - 1},
		al_map_rgb(150, 150, 156), edge, 0.8f); // 門的厚度
	if(door5_mirror.empty()) return;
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
static double magicB_swipe_start = -1;  // 開始刷卡的時間（al_get_time），-1 = 還沒刷
static constexpr double magicB_swipe_time = 1.0; // 卡片貼著幾秒
static bool magicB_cube_taken = false;  // B 格裡的純黑方塊撿走了沒
static bool magicB_is_open() { return magicB_swipe_start >= 0 && al_get_time() - magicB_swipe_start >= magicB_swipe_time; }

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
	if(magicB_swipe_start < 0) return;
	const float x1 = magicB_area.x1, y1 = magicB_area.y1, x2 = magicB_area.x2, y2 = magicB_area.y2, c = x2 - x1;
	const double t = (al_get_time() - magicB_swipe_start) / magicB_swipe_time;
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
	if(!magicB_cube_taken) {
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
	const char *want = !door5_mirror.empty() ? "blue_2" : (magic5_open ? "blue_3" : "blue_1");
	for(const char *id : {"blue_1", "blue_2", "blue_3"}) vm.set_laser(id, std::string(id) == want);
	laser_box_lit[0] = !door5_mirror.empty();
}

// 拿著三角鏡點 5 那格打開的門背面（黑色）：鏡子從物品欄拿掉，黑色面自動貼齊門背面（使用者 2026-12-17 要求）
static bool
try_door5_mirror(ViewManager &vm, const std::string &item) {
	if(!magic5_open || !door5_mirror.empty() || (item != ItemId::tri_mirror1 && item != ItemId::tri_mirror2)) return false;
	vm.inventory.remove(item);
	door5_mirror = item;
	update_blue_pattern(vm); // 藍色雷射開著的話換成被鏡子反射的 blue_2，第 3 面雷射箱的藍燈亮
	check_laser_box(vm);
	return true;
}

// 拿著灰色 USB 插進孔：插上、USB 從物品欄拿掉，中間那格打開
static bool
try_magic_usb(ViewManager &vm, const std::string &item) {
	if(item != ItemId::usb_gray || magic_usb_in) return false;
	vm.inventory.remove(item);
	magic_usb_in = true;
	magic5_open = true;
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
		if(item_id == ItemId::key_card && magicB_swipe_start < 0 && q.overlap(magicB_area)) {
			magicB_swipe_start = al_get_time();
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
		if(magicB_is_open() && !magicB_cube_taken && q.overlap(magicB_area)) {
			magicB_cube_taken = true;
			vm_.inventory.add(ItemId::black_cube);
			return false;
		}
		if(!magic5_open || !q.overlap(magic5_area) || (tri_taken[0] && tri_taken[1])) return true;
		// 點一次兩個一起拿，分開放進物品欄兩格（使用者 2026-12-17 要求）
		tri_taken[0] = tri_taken[1] = true;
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

// 第 4 面左邊的出口門（使用者 2026-12-18 要求）：點門打開特寫，拿純黑方片點門，方片吸附在門上（右邊門把的位置）
static bool exit_piece_on = false; // 黑方片吸在出口門上了沒

// 方片在門上的位置（照使用者 2026-12-18 草圖 IMG_0215）：門把的位置，靠門的右邊、門高一半，
// 中心 x 在門寬 86% 的地方，邊長 = 門寬 0.17
static bool exit_door_open = false; // 出口門打開了沒（黑方片吸上去後再點方片）
static bool exit_mirror_on = false; // 長方形鏡子平放在出口門上了沒（第二關，使用者 2026-12-18 草圖 IMG_0219）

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
	if(!exit_door_open) {
		draw_exit_strokes(exit_digits_layout((float)x1, (float)y1, (float)x2, (float)y2), ON_DOOR, false, al_map_rgb(40, 40, 46));
		if(exit_mirror_on) draw_exit_flat_mirror((float)x1, (float)y1, (float)x2, (float)y2);
		if(!exit_piece_on) draw_exit_star((float)(x1 + w * 0.86), (float)(y1 + h * 0.5), w * 0.085f);
		else draw_black_cube((float)(x1 + w * 0.86), (float)(y1 + h * 0.5), w * 0.17f);
		return;
	}
	const float X1 = (float)x1, Y1 = (float)y1, X2 = (float)x2, Y2 = (float)y2;
	const ALLEGRO_COLOR color = al_map_rgb(0xEC, 0xFF, 0xFF), edge = door_edge_color(color);
	// 照使用者 2026-12-18 草圖 IMG_0216（只是示意，要用正常比例）：門往房間裡（玩家這邊）打開快 90 度，鉸鏈在左邊，
	// 門板畫成門口左邊一片窄的四邊形，外緣離玩家比較近所以上下都比門高一點（跟魔方陣小門同樣畫法）。
	// 看到的是門背面，黑方片在另一面所以看不到（使用者要求）。門口是黑的
	al_draw_filled_rectangle(X1, Y1, X2, Y2, al_map_rgb(20, 20, 24));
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
		if(exit_mirror_on) { exit_mirror_on = false; vm.inventory.add(ItemId::hand_mirror); }
	}
	// 拿黑方片點門：從物品欄拿掉，吸在門上
	bool on_use(const Point &m, const std::string &item_id) override {
		if(exit_door_open || !m.overlap(door)) return false;
		// 長方形鏡子：平放在門上，右上角對齊星星（第二關）
		if(item_id == ItemId::hand_mirror && !exit_mirror_on) {
			vm.inventory.remove(item_id);
			exit_mirror_on = true;
			return true;
		}
		if(item_id != ItemId::black_cube || exit_piece_on) return false;
		// 只有點在星星那塊才吸上去（使用者 2026-12-18 要求），點門的其他地方什麼都不顯示
		if(!m.overlap(exit_piece_rect(door.x1, door.y1, door.x2, door.y2))) return false;
		vm.inventory.remove(item_id);
		exit_piece_on = true;
		return true;
	}
	// 方片吸上去之後再點方片：門向內打開（特寫不關）；門打開之後再點門：逃脫成功（使用者 2026-12-18 要求，跳到結束畫面）；
	// 其他地方點一下關掉特寫
	bool on_click(const Point &m) override {
		if(exit_door_open && m.overlap(door)) {
			vm.escape_requested = true;
			return false;
		}
		if(exit_piece_on && !exit_door_open && m.overlap(exit_piece_rect(door.x1, door.y1, door.x2, door.y2))) {
			exit_door_open = true;
			if(exit_mirror_on) { exit_mirror_on = false; vm.inventory.add(ItemId::hand_mirror); } // 門打開前鏡子收回物品欄
			return false;
		}
		// 點平放在門上的鏡子：拿回物品欄
		if(exit_mirror_on && !exit_door_open && m.overlap(exit_mirror_rect((float)door.x1, (float)door.y1, (float)door.x2, (float)door.y2))) {
			exit_mirror_on = false;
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

void
build_room_views(ViewManager &VM) {
	const ALLEGRO_COLOR room1 = al_map_rgb(255, 255, 255); // 隔間一：白色
	const ALLEGRO_COLOR room2 = al_map_rgb(255, 255, 255); // 隔間二：白色

	// 道具：紅色 USB（隔間一東北角層架最下層）、綠色 USB（隔間二電腦桌上），點了就撿進物品欄（使用者 2026-12-16 要求）
	green_usb_taken = false;
	for(bool &o : drawer_open) o = false;
	for(int &sg : box_segs) sg = 0;
	keypad_plugged = false;
	desk_screen_awake = false;
	box_open = false;
	box_inner_open = false;
	box_usb_taken = false;
	ac_vent_open = false;
	laser_box_open = key_card_taken = false;
	cabinet5_right_open = false;
	lock_mirror_taken = false;
	cabinet5_left_open = false;
	pad7_mirror.clear();
	magic_usb_in = false;
	magic5_open = false;
	magicB_swipe_start = -1;
	magicB_cube_taken = false;
	exit_piece_on = false;
	exit_door_open = false;
	exit_mirror_on = false;
	tri_taken[0] = tri_taken[1] = false;
	door5_mirror.clear();
	laser_box_lit[0] = laser_box_lit[1] = laser_box_lit[2] = false;
	{
		auto card = std::make_unique<ElementCardItem>(); // 綠色抽屜裡的卡片（不放在任何視角，從抽屜櫃特寫撿）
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
		teddy_cut = teddy_usb_taken = false;
		bear.on_use = [&VM](const std::string &item) {
			if(item != ItemId::scissors || teddy_cut) return false;
			teddy_cut = true;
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
				if(teddy_cut && !teddy_usb_taken) draw_usb_icon(r, al_map_rgb(60, 120, 230), al_map_rgb(25, 55, 120));
			};
			tu.on_click = [&VM]() {
				if(!teddy_cut || teddy_usb_taken) return;
				teddy_usb_taken = true;
				VM.inventory.add("usb_blue");
				VM.set_hotspot_enabled("R1_W", "teddy_usb", false);
			};
			VM.add_hotspot("R1_W", tu);
			VM.set_hotspot_enabled("R1_W", "teddy_usb", false);
		}
		// 冷氣裡的電池：冷氣打開（特寫關掉、看得到房間）後，從出風口中間自由落下，橫躺在泰迪熊頭上；點它撿起來
		ac_battery_state = 0;
		const float blen = (float)(BatteryItem::length_h * (f.y2 - f.y1)), bth = blen * (float)BatteryItem::thick_ratio;
		const float start_y = (float)f.y1 + 72;                          // 出風口（冷氣底面）的高度
		const float rest_y = bear_y2 - (teddy_ref_bottom - teddy_ref_head_top) * bs - bth + 2; // 泰迪熊頭頂（中線上）
		Hotspot ab = make_hotspot(0, 0, 0, 0, "", "");
		ab.area = Rectangle(cx - blen / 2 - 4, rest_y - 4, cx + blen / 2 + 4, rest_y + bth + 4);
		ab.id = "ac_battery";
		ab.painter = [&VM, cx, blen, bth, start_y, rest_y](const Rectangle &) {
			if(ac_battery_state == 0 || ac_battery_state == 4) return;
			if(ac_battery_state == 1) {
				if(VM.popup_open()) return;                                  // 還在看遙控器特寫：等關掉再掉，玩家才看得到
				ac_battery_state = 2;
				ac_battery_fall_start = al_get_time();
			}
			float y = rest_y;
			if(ac_battery_state == 2) {
				const double t = al_get_time() - ac_battery_fall_start, g = 1800;   // 自由落體 y = y0 + g t^2 / 2（像素／秒²）
				y = (float)(start_y + g * t * t / 2);
				if(y >= rest_y) { y = rest_y; ac_battery_state = 3; }
			}
			BatteryItem::draw_battery(Rectangle(cx - blen / 2, y, cx + blen / 2, y + bth), false);
		};
		ab.on_click = [&VM]() {
			if(ac_battery_state != 3) return;
			ac_battery_state = 4;
			VM.inventory.add(ItemId::battery);
		};
		VM.add_hotspot("R1_W", ab);
	}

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
		auto gusb = std::make_unique<UsbItem>("usb_green", "Green USB", al_map_rgb(70, 200, 80), al_map_rgb(25, 105, 35),
			[](ViewManager &) { green_usb_taken = true; }); // 外觀由電腦桌畫，撿走後桌上就不畫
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
		study_drawer_open[0] = study_drawer_open[1] = false;
		scissors_taken = false;
		VM.add_item(std::make_unique<ScissorsItem>());
		for(int k = 0; k < 2; ++k) {
			const Rectangle d = study_drawer_rect(R, k);
			Hotspot dr = make_hotspot(0, 0, 0, 0, "", "");
			dr.area = Rectangle(d.x1 - 3, d.y1, d.x2 + 3, d.y2 + study_drawer_pull + 3);
			dr.id = k == 0 ? "study_drawer_left" : "study_drawer_right";
			dr.painter = [](const Rectangle &) {}; // 外觀由 draw_study_desk 畫
			dr.on_click = [k]() { study_drawer_open[k] = !study_drawer_open[k]; };
			VM.add_hotspot("R2_S", dr);
		}
		Hotspot sc = make_hotspot(0, 0, 0, 0, "", "");
		sc.area = study_drawer_inside(R, 1);
		sc.id = "study_scissors";
		sc.painter = [](const Rectangle &) {}; // 外觀由 draw_study_desk 畫
		sc.on_click = [&VM]() {
			if(!study_drawer_open[1] || scissors_taken) { study_drawer_open[1] = !study_drawer_open[1]; return; } // 沒剪刀時跟點抽屜一樣
			scissors_taken = true;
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
			if((item != ItemId::tri_mirror1 && item != ItemId::tri_mirror2) || !pad7_mirror.empty()) return false;
			VM.inventory.remove(item);
			pad7_mirror = item;
			update_green_pattern(VM); // 綠色雷射開著的話換成 green_2
			check_laser_box(VM);
			return true;
		};
		VM.add_hotspot("R2_S", pad);
	}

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
		auto kp = std::make_unique<KeypadItem>();
		kp->place("R2_E", VM.shelf_keypad_area(false));
		kp->place("R2_S", VM.shelf_keypad_area(true));
		VM.add_item(std::move(kp));
	}

	// 機關：第 1、2 面牆之間（隔間一東北角）層架的第二層，放著魔術方塊和旁邊的電池座（放一顆電池）
	// 東北角 = 朝北(R1_N)的右邊層架 = 朝東(R1_E)的左邊層架，兩個視角都要放熱點
	VM.get_view("R1_N")->rubik_right = 1;
	VM.get_view("R1_E")->rubik_left = 1;
	// 同一個層架（隔間一東北角）的最下層放一個紅色 USB（使用者 2026-12-16 要求）
	VM.get_view("R1_N")->usb_right = true;
	VM.get_view("R1_E")->usb_left = true;
	// 紅色 USB：第 1、2 面都看得到，兩邊都放熱點；撿走後兩邊都不畫、熱點都關掉
	{
		auto usb = std::make_unique<UsbItem>("usb_red", "Red USB", al_map_rgb(235, 50, 55), al_map_rgb(120, 20, 25),
			[](ViewManager &vm) { vm.get_view("R1_N")->usb_right = false; vm.get_view("R1_E")->usb_left = false; });
		usb->place("R1_N", VM.shelf_usb_area(false)); // 外觀由層架畫好了
		usb->place("R1_E", VM.shelf_usb_area(true));
		VM.add_item(std::move(usb));
	}
	// 藍色 USB（使用者 2026-12-18 要求）：用來打開第 3 面藍色抽屜。原本放在開局物品欄，
	// 同一天改成藏在泰迪熊肚子裡：用剪刀點泰迪熊才會掉在熊旁邊的地上（teddy_usb 熱點）
	VM.add_item(std::make_unique<UsbItem>("usb_blue", "Blue USB", al_map_rgb(60, 120, 230), al_map_rgb(25, 55, 120), nullptr));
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
	VM.add_item(std::make_unique<KeyCardItem>());
	VM.add_popup(ItemId::key_card, std::make_unique<KeyCardCloseup>()); // 物品欄點兩下看卡片特寫（可以翻面）
	// 隔間門的鑰匙：一開始就在物品欄裡（使用者 2026-12-16 要求），房間裡不會出現
	VM.add_item(std::make_unique<DoorKeyItem>());
	// 三原色海報：貼在隔間門背面，撕下來才放進物品欄（peel_door_poster）
	VM.add_item(std::make_unique<ColorPosterItem>());
	// 2026-12-18 改：金色鑰匙不在開局物品欄，放在第 1 面層架的 308 密碼櫃裡（ShelfSafeCloseup 裡點來撿）
	// 冷氣遙控器（使用者 2026-12-18 要求額外做的）：先直接放在物品欄，用途和放的位置還沒定
	VM.add_item(std::make_unique<BlackCubeItem>()); // 魔方陣 B 格裡的純黑方塊（MagicCloseup 裡撿）
	// 遙控器 2026-12-18 改：放在第 5 面上鎖櫃子的右邊（加在第 5 面那段程式，熱點才會蓋在櫃子上面）
	// 第二關的長方形鏡子（使用者 2026-12-18 要求）：先放在開局物品欄
	VM.add_item(std::make_unique<HandMirrorItem>());
	// 2026-12-18 改：鏡子不在開局物品欄，放在第 3 面紅色抽屜的 7698 密碼箱裡（DrawerCloseup 裡點來撿）
	VM.add_popup(ItemId::hand_mirror, std::make_unique<HandMirrorCloseup>()); // 物品欄點兩下看鏡子特寫
	{
		// 遙控器的電池（Battery 4）：2026-12-18 使用者要求先拿出來放在開局物品欄，遙控器裡兩個凹槽都是空的
		remote_cover_open = false;
		remote_slot = "";
		auto b4 = std::make_unique<BatteryItem>(ItemId::battery4, "Battery");
		PickupItem *b4_ptr = b4.get();
		VM.add_item(std::move(b4));
		// 2026-12-18 再改：不放開局物品欄，放在第 3 面藍色抽屜裡（DrawerCloseup 裡點來撿）
		drawer_battery_taken = false;
		VM.add_popup(ItemId::ac_remote, std::make_unique<AcRemoteCloseup>(VM, b4_ptr)); // 物品欄點兩下看遙控器特寫（可以翻面）
	}
	// 灰色 USB（使用者 2026-12-17 要求，顏色跟第一關魔方陣櫃子一樣的金屬灰）：一開始就在物品欄，用途還沒定
	// 2026-12-18 改：不在開局物品欄，放在第 5 面 873 密碼箱裡（DigitBoxCloseup 裡點來撿）
	{
		auto gu = std::make_unique<UsbItem>(ItemId::usb_gray, "Gray USB", al_map_rgb(200, 200, 205), al_map_rgb(110, 110, 118),
			[](ViewManager &) { box_usb_taken = true; });
		box_usb_item = gu.get();
		VM.add_item(std::move(gu));
	}
	// 第 5 面櫃子的鑰匙：銀色（跟金色的隔間門鑰匙不同，使用者要求），拿它點第 5 面的櫃子就打開。
	// 2026-12-18 使用者要求改成藏在三原色海報背面：海報撕下來後在物品欄特寫翻到背面，點鑰匙才撿起來
	{
		auto ck = std::make_unique<DoorKeyItem>(ItemId::cabinet_key, "Key", al_map_rgb(195, 198, 205), al_map_rgb(95, 98, 105));
		PickupItem *ck_ptr = ck.get();
		VM.add_item(std::move(ck));
		VM.add_popup(ItemId::color_poster, std::make_unique<ColorPosterCloseup>(VM, ck_ptr)); // 物品欄點兩下看海報特寫（可以翻面）
	}
	// 兩個三角鏡（使用者 2026-12-17 草圖）：放在第 1 面魔方陣 5 那格裡，打開後在特寫裡點來撿（pick_tri_mirror）
	VM.add_item(std::make_unique<TriangleMirrorItem>(ItemId::tri_mirror1, "Triangle Mirror"));
	VM.add_item(std::make_unique<TriangleMirrorItem>(ItemId::tri_mirror2, "Triangle Mirror 2"));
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

	// 小正方形鏡子：掛在正面牆上，中心在正中間的垂直線和紅色雷射高度線（魔方雷射口的高度）交叉的地方，邊長 72（2026-12-16 使用者要求從灰線改成紅線）
	// center_square()：算出這個位置（第一關魔方陣的中間格也用同一個位置和大小）
	const double square_half = 36; // 邊長 72
	auto center_square = [&VM, square_half]() {
		Rectangle f = VM.front_wall();
		const double wall_h = f.y2 - f.y1;
		const double h = laser_height;                               // 紅線的高度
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

	// 第 3 面牆（R1_S）：跟第 5 面一樣，小正方形鏡子前面擋著保險箱材質的薄箱子，下面是三層抽屜櫃（用把手，沒有鎖）（照使用者草圖）
	{
		const Rectangle m = center_square();
		const Rectangle f = VM.front_wall();
		const double cx = (m.x1 + m.x2) / 2;
		Hotspot box = make_hotspot(0, 0, 0, 0, "", "");
		box.area = Rectangle(m.x1 - 3, m.y1 - 3, m.x2 + 3, m.y2 + 3);
		box.painter = draw_laser_box; // 斜放的雷射箱（使用者 2026-12-17 草圖）
		box.id = "mirror_box_3";
		// 打開後點箱子：拿走裡面的卡片，順便打開卡片特寫
		box.on_click = [&VM]() {
			if(!laser_box_open || key_card_taken) return;
			key_card_taken = true;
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
	square_mirror("R2_N");

	// 第 5 面牆（R2_N）：小正方形鏡子前面擋著一個保險箱材質的薄箱子（正面跟鏡子一樣大），箱子放在一個比它寬的上鎖櫃子上（照使用者草圖）
	{
		const Rectangle m = center_square();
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
			if(item != ItemId::cabinet_key || cabinet5_right_open) return false;
			VM.inventory.remove(item);
			cabinet5_right_open = true; // 插入鑰匙：只有右門彈開
			if(!VM.inventory.has(ItemId::ac_remote)) VM.set_hotspot_enabled("R2_N", ItemId::ac_remote, true); // 露出右邊的遙控器
			return true;
		};
		// 點櫃子：還鎖著就說鎖著；右門開了、左門還關著就打開左門
		cab.on_click = [&VM]() {
			if(!cabinet5_right_open) VM.show_message("It's locked.");
			else if(!cabinet5_left_open) {
				cabinet5_left_open = true;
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
			shelf_cube_taken[k] = false;
			VM.add_item(std::make_unique<NumCubeItem>(shelf_cubes[k].digit));
		}
	}

	// 第一關：機關 1 的魔方陣，在第 1 面牆（R1_N）。一整個立體的薄櫃子（看得到頂面和兩側），正面用門縫分成 3x3 格；
	// 中間那格（5）的位置和大小跟第 3、5 面牆的小正方形鏡子一樣
	// 格子上的字還是 proposal 示意圖的暫定內容，等決定正確盤面再改
	{
		const char *cells[9] = {"4", "C", "2",
		                        "3", "5", "A",
		                        "D", "1", "B"};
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

	// 跳出式特寫（見 Closeup.h）：熱點的 zoom 設成這裡的名字，點了就會打開
	//   magic：數字板，把 R1_N 裡 zoom == "magic" 的熱點（櫃子、九格、提示方塊）原樣放大
	//   rubik：魔術方塊和電池座，第 1、2 面不管點哪一個都打開這一張
	//   rubik2：第二顆魔方和牆上電池座，第 6、7 面不管點哪一個都打開這一張
	VM.add_popup("magic", std::make_unique<MagicCloseup>(VM, magic_usb_hole)); // 可以在特寫裡插 USB
	//   rubik 的電池座：拿電池點它，電池放進去，第一顆魔方射出藍色雷射（使用者 2026-12-16 要求）
	//   door_light：貼著三原色圖的門（隔間門背面），點門上的圖打開
	VM.add_popup("door_light", std::make_unique<DoorLightCloseup>(VM));
	holder1_battery.clear();
	holder2_battery[0].clear();
	holder2_battery[1].clear();
	// 把電池拆下來還給物品欄（電池座要能拆卸，使用者 2026-12-18 要求）
	auto give_back = [&VM](std::string &id) {
		const std::string b = id.empty() ? std::string(ItemId::battery) : id;
		id.clear();
		VM.inventory.add(b);
	};
	VM.add_popup("rubik", std::make_unique<RubikCloseup>(VM, [&VM](const std::string &item) {
		if(!ItemId::is_battery(item) || VM.flag(GameFlag::battery1)) return false;
		VM.inventory.remove(item);
		holder1_battery = item;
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
		laser_box_lit[0] = false;
		give_back(holder1_battery);
	}));
	//   rubik2 的兩格電池座：一次放一顆電池（先左格再右格），放滿兩顆時紅色、綠色雷射同時打開（使用者 2026-12-16 要求）
	VM.add_popup("rubik2", std::make_unique<Rubik2Closeup>(VM, [&VM](const std::string &item) {
		if(!ItemId::is_battery(item)) return false;
		const bool has_left = VM.flag(GameFlag::battery2_left), has_right = VM.flag(GameFlag::battery2_right);
		if(has_left && has_right) return false;
		VM.inventory.remove(item);
		VM.set_flag(has_left ? GameFlag::battery2_right : GameFlag::battery2_left);
		holder2_battery[has_left ? 1 : 0] = item;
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
		laser_box_lit[1] = laser_box_lit[2] = false;
		give_back(holder2_battery[slot]);
	}));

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
		tri_taken[0] = tri_taken[1] = true;
		door5_mirror = ItemId::tri_mirror1; // 第 1 面魔方陣 5 那格的黑色門背面
		update_blue_pattern(VM);
		pad7_mirror = ItemId::tri_mirror2;  // 第 7 面下層置物板上的黑色正方形
		update_green_pattern(VM);
	}

	// 遊戲開始時看的方向
	VM.go_to("R1_N");
}
