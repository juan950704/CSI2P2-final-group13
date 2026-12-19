#ifndef GAME_H_INCLUDED
#define GAME_H_INCLUDED

#include <allegro5/allegro.h>
#include <allegro5/allegro_audio.h>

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
		START, // 開始選單（一張圖 + 右下角 START）；遊戲中按 MENU 也回到這裡，計時暫停 -> ROOM
		ROOM,  // 密室逃脫主體（視角系統） -> PAUSE, END
		PAUSE, // -> ROOM
		ESCAPED, // 逃脫成功畫面（打開出口門後再點門），按 Esc 結束
		TIME_UP, // 15 分鐘到了的失敗畫面，按 Esc 結束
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
	ALLEGRO_SAMPLE_INSTANCE *bgm = nullptr; // 背景音樂：從開始選單一路循環播到逃脫成功或時間到
};

#endif
