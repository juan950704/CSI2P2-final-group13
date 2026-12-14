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
 * @brief The function processes all data update.
 * @details The behavior of the whole game body is determined by its state.
 * @return Whether the game should keep running (true) or reaches the termination criteria (false).
 * @see Game::STATE
 */
bool
Game::game_update() {
	DataCenter *DC = DataCenter::get_instance();
	SoundCenter *SC = SoundCenter::get_instance();

	switch(state) {
		case STATE::START: {
			// TODO: 開始畫面（主選單、遊戲規則）之後做在這裡
			debug_log("<Game> state: change to ROOM\n");
			state = STATE::ROOM;
			break;
		} case STATE::ROOM: {
			if(DC->key_state[ALLEGRO_KEY_P] && !DC->prev_key_state[ALLEGRO_KEY_P]) {
				debug_log("<Game> state: change to PAUSE\n");
				state = STATE::PAUSE;
			}
			break;
		} case STATE::PAUSE: {
			// 選單打開中：點 CONTINUE、再點一次右側欄的 MENU、按 P 或 Esc 都會回到遊戲
			bool clicked = DC->mouse_state[1] && !DC->prev_mouse_state[1];
			bool resume = (clicked && DC->mouse.overlap(continue_button()))
				|| (clicked && DC->mouse.overlap(view_manager->menu_button()))
				|| (DC->key_state[ALLEGRO_KEY_P] && !DC->prev_key_state[ALLEGRO_KEY_P])
				|| (DC->key_state[ALLEGRO_KEY_ESCAPE] && !DC->prev_key_state[ALLEGRO_KEY_ESCAPE]);
			if(resume) {
				debug_log("<Game> state: change to ROOM\n");
				state = STATE::ROOM;
			}
			break;
		} case STATE::END: {
			return false;
		}
	}
	if(state == STATE::ROOM) {
		SC->update();
		view_manager->update();
		if(view_manager->menu_requested) {
			view_manager->menu_requested = false;
			debug_log("<Game> state: change to PAUSE\n");
			state = STATE::PAUSE;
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
	if(state == STATE::ROOM || state == STATE::PAUSE)
		view_manager->draw();
	if(state == STATE::PAUSE) {
		// 選單：把遊戲畫面蓋暗，中間一塊選單框，裡面有 CONTINUE 按鈕
		const double W = DC->window_width, H = DC->window_height;
		al_draw_filled_rectangle(0, 0, W, H, al_map_rgba(0, 0, 0, 150));
		al_draw_filled_rounded_rectangle(W / 2 - 200, H / 2 - 130, W / 2 + 200, H / 2 + 130, 12, 12, al_map_rgb(45, 45, 50));
		al_draw_rounded_rectangle(W / 2 - 200, H / 2 - 130, W / 2 + 200, H / 2 + 130, 12, 12, al_map_rgb(20, 20, 20), 3);
		al_draw_text(FC->caviar_dreams[FontSize::LARGE], al_map_rgb(235, 235, 235),
			W / 2, H / 2 - 100, ALLEGRO_ALIGN_CENTRE, "MENU");
		Rectangle btn = continue_button();
		bool hover = DC->mouse.overlap(btn);
		al_draw_filled_rounded_rectangle(btn.x1, btn.y1, btn.x2, btn.y2, 8, 8,
			hover ? al_map_rgb(230, 140, 0) : al_map_rgb(0xBE, 0xBE, 0xBE));
		ALLEGRO_FONT *font = FC->caviar_dreams[FontSize::MEDIUM];
		al_draw_text(font, al_map_rgb(255, 255, 255), btn.center_x(), btn.center_y() - al_get_font_line_height(font) / 2.,
			ALLEGRO_ALIGN_CENTRE, "CONTINUE");
	}
	al_flip_display();
}

Game::~Game() {
	delete view_manager;
	if(display) al_destroy_display(display);
	if(timer) al_destroy_timer(timer);
	if(event_queue) al_destroy_event_queue(event_queue);
}
