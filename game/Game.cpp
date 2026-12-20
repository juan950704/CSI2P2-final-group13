#include "Game.h"
#include "Utils.h"
#include "data/DataCenter.h"
#include "data/SoundCenter.h"
#include "data/ImageCenter.h"
#include "data/FontCenter.h"
#include "view/ViewManager.h"
#include <allegro5/allegro_primitives.h>
#include <allegro5/allegro_font.h>
#include <allegro5/allegro_ttf.h>
#include <allegro5/allegro_image.h>
#include <allegro5/allegro_acodec.h>
#include <vector>
#include <algorithm>
#include <cstring>

// fixed settings
constexpr char game_icon_img_path[] = "./assets/image/game_icon.png";

/**
 * @brief Game entry.
 * @details The function processes all allegro events and update the event state to a generic data storage (i.e. DataCenter).
 * For timer event, the game_update and game_draw function will be called if and only if the current is timer.
 */
void
Game::execute() {
	DataCenter *DC = DataCenter::get_instance();
	// main game loop
	bool run = true;
	while(run) {
		// process all events here
		al_wait_for_event(event_queue, &event);
		switch(event.type) {
			case ALLEGRO_EVENT_TIMER: {
				run &= game_update();
				game_draw();
				break;
			} case ALLEGRO_EVENT_DISPLAY_CLOSE: { // stop game
				run = false;
				break;
			} case ALLEGRO_EVENT_KEY_DOWN: {
				DC->key_state[event.keyboard.keycode] = true;
				break;
			} case ALLEGRO_EVENT_KEY_UP: {
				DC->key_state[event.keyboard.keycode] = false;
				break;
			} case ALLEGRO_EVENT_MOUSE_AXES: {
				DC->mouse.x = event.mouse.x;
				DC->mouse.y = event.mouse.y;
				break;
			} case ALLEGRO_EVENT_MOUSE_BUTTON_DOWN: {
				DC->mouse_state[event.mouse.button] = true;
				break;
			} case ALLEGRO_EVENT_MOUSE_BUTTON_UP: {
				DC->mouse_state[event.mouse.button] = false;
				break;
			} default: break;
		}
	}
}

/**
 * @brief Initialize all allegro addons and the game body.
 * @details Only one timer is created since a game and all its data should be processed synchronously.
 */
Game::Game(bool testMode) : view_manager(nullptr) {
	DataCenter *DC = DataCenter::get_instance();
	GAME_ASSERT(al_init(), "failed to initialize allegro.");

	// initialize allegro addons
	bool addon_init = true;
	addon_init &= al_init_primitives_addon();
	addon_init &= al_init_font_addon();
	addon_init &= al_init_ttf_addon();
	addon_init &= al_init_image_addon();
	addon_init &= al_init_acodec_addon();
	GAME_ASSERT(addon_init, "failed to initialize allegro addons.");

	if(testMode) {
		timer = nullptr;
		event_queue = nullptr;
		display = nullptr;
		debug_log("Game initialized in test mode.\n");
		return;
	}

	// initialize events
	bool event_init = true;
	event_init &= al_install_keyboard();
	event_init &= al_install_mouse();
	event_init &= al_install_audio();
	GAME_ASSERT(event_init, "failed to initialize allegro events.");

	// initialize game body
	GAME_ASSERT(
		timer = al_create_timer(1.0 / DC->FPS),
		"failed to create timer.");
	GAME_ASSERT(
		event_queue = al_create_event_queue(),
		"failed to create event queue.");
	GAME_ASSERT(
		display = al_create_display(DC->window_width, DC->window_height),
		"failed to create display.");

	debug_log("Game initialized.\n");
	game_init();
}

/**
 * @brief Initialize all auxiliary resources.
 */
void
Game::game_init() {
	SoundCenter *SC = SoundCenter::get_instance();
	ImageCenter *IC = ImageCenter::get_instance();
	FontCenter *FC = FontCenter::get_instance();
	// set window icon
	game_icon = IC->get(game_icon_img_path);
	al_set_display_icon(display, game_icon);

	// register events to event_queue
    al_register_event_source(event_queue, al_get_display_event_source(display));
    al_register_event_source(event_queue, al_get_keyboard_event_source());
    al_register_event_source(event_queue, al_get_mouse_event_source());
    al_register_event_source(event_queue, al_get_timer_event_source(timer));

	// init sound setting
	SC->init();

	// init font setting
	FC->init();

	view_manager = new ViewManager();
	view_manager->init();

	// 背景音樂（使用者 2026-12-18 提供）：從開始選單就開始循環播放，逃脫成功或時間到時停掉
	bgm = SC->play("./assets/sound/bgm.mp3", ALLEGRO_PLAYMODE_LOOP);

	// game start
	debug_log("Game state: change to START\n");
	state = STATE::START;
	al_start_timer(timer);
}

/**
 * @brief 選單（暫停畫面）上 CONTINUE 按鈕的位置：畫面正中間。
 */
static Rectangle
continue_button() {
	DataCenter *DC = DataCenter::get_instance();
	double cx = DC->window_width / 2., cy = DC->window_height / 2.;
	return Rectangle(cx - 130, cy + 10, cx + 130, cy + 70);
}

/**
 * @brief 畫面左上角的暫停鍵（使用者 2026-12-20 要求）：遊戲中點它打開暫停畫面，暫停中點它（顯示成播放鍵）回到遊戲。
 * 跟按 P 是同一個功能。
 */
static Rectangle
pause_button() {
	return Rectangle(12, 12, 60, 60);
}

static void
draw_pause_button(bool paused) {
	DataCenter *DC = DataCenter::get_instance();
	const Rectangle b = pause_button();
	const bool hover = DC->mouse.overlap(b);
	al_draw_filled_rounded_rectangle(b.x1, b.y1, b.x2, b.y2, 8, 8, hover ? al_map_rgba(60, 60, 60, 230) : al_map_rgba(0, 0, 0, 170));
	al_draw_rounded_rectangle(b.x1, b.y1, b.x2, b.y2, 8, 8, al_map_rgb(255, 255, 255), hover ? 2.5f : 1.5f);
	const float cx = b.center_x(), cy = b.center_y(), s = (b.x2 - b.x1) * 0.22f;
	const ALLEGRO_COLOR white = al_map_rgb(255, 255, 255);
	if(paused) // 播放鍵（三角形）：點了繼續
		al_draw_filled_triangle(cx - s * 0.8f, cy - s, cx - s * 0.8f, cy + s, cx + s * 1.1f, cy, white);
	else { // 暫停鍵（兩條直線）
		al_draw_filled_rectangle(cx - s * 0.9f, cy - s, cx - s * 0.25f, cy + s, white);
		al_draw_filled_rectangle(cx + s * 0.25f, cy - s, cx + s * 0.9f, cy + s, white);
	}
}

/**
 * @brief 開始選單（使用者 2026-12-18 要求：用一張圖當選單）右下角 START 按鈕的位置。
 */
static Rectangle
start_button() {
	DataCenter *DC = DataCenter::get_instance();
	const double W = DC->window_width, H = DC->window_height;
	return Rectangle(W - 270, H - 110, W - 40, H - 40);
}
constexpr char menu_img_path[] = "./assets/image/menu.png";

/**
 * @brief 把一張圖畫滿整個視窗。cover = true：等比例放大到蓋滿（多的裁掉，keep_top 時只從下面裁，上緣的字才不會被切掉）；
 * false：等比例放到最大、整張看得到，旁邊補黑邊。
 */
static void
draw_fullscreen_image(const char *path, bool cover, bool keep_top = false) {
	DataCenter *DC = DataCenter::get_instance();
	const double W = DC->window_width, H = DC->window_height;
	ALLEGRO_BITMAP *bmp = ImageCenter::get_instance()->get(path);
	al_clear_to_color(al_map_rgb(0, 0, 0));
	if(!bmp) return;
	const double bw = al_get_bitmap_width(bmp), bh = al_get_bitmap_height(bmp);
	if(cover) {
		const double sc = std::max(W / bw, H / bh), sw = W / sc, sh = H / sc;
		al_draw_scaled_bitmap(bmp, (bw - sw) / 2, keep_top ? 0 : (bh - sh) / 2, sw, sh, 0, 0, W, H, 0);
	} else {
		const double sc = std::min(W / bw, H / bh);
		al_draw_scaled_bitmap(bmp, 0, 0, bw, bh, (W - bw * sc) / 2, (H - bh * sc) / 2, bw * sc, bh * sc, 0);
	}
}

/**
 * @brief The function processes all data update.
 * @details The behavior of the whole game body is determined by its state.
 * @return Whether the game should keep running (true) or reaches the termination criteria (false).
 * @see Game::STATE
 */
bool
Game::game_update() {
	DataCenter *DC = DataCenter::get_instance();
	SoundCenter *SC = SoundCenter::get_instance();

	// 背景音樂只播到 2:40 就跳回開頭（使用者 2026-12-19 要求，原本 2:39）：每一格檢查播放位置，超過就拉回 0
	// （allegro 5.2 的 sample instance 沒有公開的設定循環點函式，所以自己檢查）
	if(bgm && al_get_sample_instance_playing(bgm)) {
		constexpr double loop_end_sec = 2 * 60 + 40;
		if(al_get_sample_instance_position(bgm) >= loop_end_sec * al_get_sample_instance_frequency(bgm))
			al_set_sample_instance_position(bgm, 0);
	}
	const STATE state_before = state;
	switch(state) {
		case STATE::START: {
			// 開始選單：整張圖當背景，點右下角的 START（或按 Enter）開始遊戲。
			// 遊戲中按右側欄的 MENU 也會回到這裡；計時只在 ROOM 狀態才會走，所以在選單時計時是暫停的，按 START 從原本的地方繼續
			bool clicked = DC->mouse_state[1] && !DC->prev_mouse_state[1];
			if((clicked && DC->mouse.overlap(start_button()))
				|| (DC->key_state[ALLEGRO_KEY_ENTER] && !DC->prev_key_state[ALLEGRO_KEY_ENTER])) {
				debug_log("<Game> state: change to ROOM\n");
				state = STATE::ROOM;
			}
			break;
		} case STATE::ROOM: {
			// 暫停：按 P 或點左上角的暫停鍵（這一格切到 PAUSE，下面就不會把這一下當成點房間）
			const bool clicked = DC->mouse_state[1] && !DC->prev_mouse_state[1];
			if((DC->key_state[ALLEGRO_KEY_P] && !DC->prev_key_state[ALLEGRO_KEY_P])
				|| (clicked && DC->mouse.overlap(pause_button()))) {
				debug_log("<Game> state: change to PAUSE\n");
				state = STATE::PAUSE;
			}
			break;
		} case STATE::PAUSE: {
			// 暫停中：點 CONTINUE、點左上角的播放鍵、再點一次右側欄的 MENU、按 P 或 Esc 都會回到遊戲
			bool clicked = DC->mouse_state[1] && !DC->prev_mouse_state[1];
			bool resume = (clicked && DC->mouse.overlap(continue_button()))
				|| (clicked && DC->mouse.overlap(pause_button()))
				|| (clicked && DC->mouse.overlap(view_manager->menu_button()))
				|| (DC->key_state[ALLEGRO_KEY_P] && !DC->prev_key_state[ALLEGRO_KEY_P])
				|| (DC->key_state[ALLEGRO_KEY_ESCAPE] && !DC->prev_key_state[ALLEGRO_KEY_ESCAPE]);
			if(resume) {
				debug_log("<Game> state: change to ROOM\n");
				state = STATE::ROOM;
			}
			break;
		} case STATE::ESCAPED:
		case STATE::TIME_UP: {
			// 結束畫面：按 Esc 關掉遊戲
			if(DC->key_state[ALLEGRO_KEY_ESCAPE] && !DC->prev_key_state[ALLEGRO_KEY_ESCAPE]) state = STATE::END;
			break;
		} case STATE::END: {
			return false;
		}
	}
	// 剛從選單切進來的那一格不更新房間，免得按 START 的那一下被當成點了房間裡的東西
	if(state == STATE::ROOM && state_before == STATE::ROOM) {
		SC->update();
		view_manager->update();
		if(view_manager->menu_requested) {
			view_manager->menu_requested = false;
			debug_log("<Game> state: change to START (menu)\n");
			state = STATE::START;
		}
		if(view_manager->escape_requested) {
			debug_log("<Game> state: change to ESCAPED\n");
			state = STATE::ESCAPED;
		} else if(view_manager->seconds_left() <= 0) {
			debug_log("<Game> state: change to TIME_UP\n");
			state = STATE::TIME_UP;
		}
		// 結束畫面（逃脫成功或時間到）：背景音樂停掉，結束音效響一次（使用者 2026-12-18 提供），之後就沒有聲音
		if(state == STATE::ESCAPED || state == STATE::TIME_UP) {
			if(bgm) al_stop_sample_instance(bgm);
			SC->play("./assets/sound/end.mp3", ALLEGRO_PLAYMODE_ONCE);
		}
		if(view_manager->quit_requested) {
			debug_log("<Game> state: change to END\n");
			state = STATE::END;
		}
	}
	// game_update is finished. The states of current frame will be previous states of the next frame.
	memcpy(DC->prev_key_state, DC->key_state, sizeof(DC->key_state));
	memcpy(DC->prev_mouse_state, DC->mouse_state, sizeof(DC->mouse_state));
	return true;
}

/**
 * @brief Draw the whole game and objects.
 */
void
Game::game_draw() {
	DataCenter *DC = DataCenter::get_instance();
	FontCenter *FC = FontCenter::get_instance();

	// Flush the screen first.
	al_clear_to_color(al_map_rgb(100, 100, 100));
	// 結束畫面（使用者 2026-12-20 要求，取代原本的兩張圖）：ADLaM Display 字型，
	// 逃脫成功是白底黑字 Escaped，下面小一點寫用了多久；時間到是黑底白字 You Failed
	if(state == STATE::ESCAPED || state == STATE::TIME_UP) {
		static ALLEGRO_FONT *end_big = al_load_ttf_font("./assets/font/ADLaMDisplay-Regular.ttf", 120, 0);
		static ALLEGRO_FONT *end_small = al_load_ttf_font("./assets/font/ADLaMDisplay-Regular.ttf", 40, 0);
		const bool won = (state == STATE::ESCAPED);
		const ALLEGRO_COLOR bg = won ? al_map_rgb(255, 255, 255) : al_map_rgb(0, 0, 0);
		const ALLEGRO_COLOR fg = won ? al_map_rgb(0, 0, 0) : al_map_rgb(255, 255, 255);
		al_clear_to_color(bg);
		const float cx = DC->window_width / 2.f, cy = DC->window_height / 2.f;
		if(end_big) {
			const float big_h = al_get_font_line_height(end_big);
			const float y = won ? cy - big_h * 0.75f : cy - big_h / 2;
			al_draw_text(end_big, fg, cx, y, ALLEGRO_ALIGN_CENTRE, won ? "Escaped" : "You Failed");
			if(won && end_small) {
				const int used = ViewManager::time_limit_sec - view_manager->seconds_left(); // 用了幾秒
				al_draw_textf(end_small, fg, cx, y + big_h * 1.05f, ALLEGRO_ALIGN_CENTRE, "using time: %02d:%02d", used / 60, used % 60);
			}
		}
	}
	if(state == STATE::START) {
		// 開始選單：圖片等比例放大到蓋滿整個視窗（多出來的部分從上下或左右裁掉），右下角黑底白字的 START
		draw_fullscreen_image(menu_img_path, true);
		// 左上角的標題（使用者 2026-12-18 要求）：ADLaM Display 字型（Google Fonts，SIL Open Font License），米色，加一點深色陰影
		static ALLEGRO_FONT *title_font = al_load_ttf_font("./assets/font/ADLaMDisplay-Regular.ttf", 72, 0);
		if(title_font) {
			const char *title = "Truth in the mirror";
			al_draw_text(title_font, al_map_rgba(0, 0, 0, 150), 44, 30, 0, title);
			al_draw_text(title_font, al_map_rgb(240, 226, 196), 40, 26, 0, title);
		}
		Rectangle btn = start_button();
		bool hover = DC->mouse.overlap(btn);
		al_draw_filled_rectangle(btn.x1, btn.y1, btn.x2, btn.y2, hover ? al_map_rgb(40, 40, 40) : al_map_rgb(0, 0, 0));
		al_draw_rectangle(btn.x1, btn.y1, btn.x2, btn.y2, al_map_rgb(255, 255, 255), hover ? 3 : 2);
		ALLEGRO_FONT *font = FC->caviar_dreams[FontSize::LARGE];
		al_draw_text(font, al_map_rgb(255, 255, 255), btn.center_x(), btn.center_y() - al_get_font_line_height(font) / 2.,
			ALLEGRO_ALIGN_CENTRE, "START");
	}
	if(state == STATE::ROOM || state == STATE::PAUSE)
		view_manager->draw();
	if(state == STATE::PAUSE) {
		// 選單：把遊戲畫面蓋暗，中間一塊選單框，裡面有 CONTINUE 按鈕
		const double W = DC->window_width, H = DC->window_height;
		al_draw_filled_rectangle(0, 0, W, H, al_map_rgba(0, 0, 0, 150));
		al_draw_filled_rounded_rectangle(W / 2 - 200, H / 2 - 130, W / 2 + 200, H / 2 + 130, 12, 12, al_map_rgb(45, 45, 50));
		al_draw_rounded_rectangle(W / 2 - 200, H / 2 - 130, W / 2 + 200, H / 2 + 130, 12, 12, al_map_rgb(20, 20, 20), 3);
		al_draw_text(FC->caviar_dreams[FontSize::LARGE], al_map_rgb(235, 235, 235),
			W / 2, H / 2 - 100, ALLEGRO_ALIGN_CENTRE, "PAUSED");
		Rectangle btn = continue_button();
		bool hover = DC->mouse.overlap(btn);
		al_draw_filled_rounded_rectangle(btn.x1, btn.y1, btn.x2, btn.y2, 8, 8,
			hover ? al_map_rgb(230, 140, 0) : al_map_rgb(0xBE, 0xBE, 0xBE));
		ALLEGRO_FONT *font = FC->caviar_dreams[FontSize::MEDIUM];
		al_draw_text(font, al_map_rgb(255, 255, 255), btn.center_x(), btn.center_y() - al_get_font_line_height(font) / 2.,
			ALLEGRO_ALIGN_CENTRE, "CONTINUE");
	}
	if(state == STATE::ROOM || state == STATE::PAUSE) draw_pause_button(state == STATE::PAUSE); // 畫在暫停的暗幕上面，暫停中也點得到
	al_flip_display();
}

Game::~Game() {
	delete view_manager;
	if(display) al_destroy_display(display);
	if(timer) al_destroy_timer(timer);
	if(event_queue) al_destroy_event_queue(event_queue);
}
