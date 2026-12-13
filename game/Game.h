#ifndef GAME_H_INCLUDED
#define GAME_H_INCLUDED

#include <allegro5/allegro.h>

class ViewManager;

/**
 * @brief Main class that runs the whole game.
 * @details All game procedures must be processed through this class.
 * （由模板 model/Game.h 改寫：拿掉塔防的 UI，加入密室逃脫的視角系統）
 */
class Game
{
public:
	void execute();
public:
	Game(bool testMode = false);
	~Game();
	void game_init();
	bool game_update();
	void game_draw();
private:
	/**
	 * @brief States of the game process in game_update.
	 * @see Game::game_update()
	 */
	enum class STATE {
		START, // 開始畫面（還沒做，目前直接進 ROOM） -> ROOM
		ROOM,  // 密室逃脫主體（視角系統） -> PAUSE, END
		PAUSE, // -> ROOM
		END
	};
	STATE state;
	ALLEGRO_EVENT event;
	ALLEGRO_BITMAP *game_icon;
private:
	ALLEGRO_DISPLAY *display;
	ALLEGRO_TIMER *timer;
	ALLEGRO_EVENT_QUEUE *event_queue;
	ViewManager *view_manager;
};

#endif
