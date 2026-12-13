#ifndef VIEWMANAGER_H_INCLUDED
#define VIEWMANAGER_H_INCLUDED

#include <map>
#include <string>
#include "View.h"

struct ALLEGRO_FONT;

/**
 * @brief 管理所有視角：目前在看哪個視角、處理點擊、畫出畫面。
 * @details 用法：Game 在 ROOM 狀態時每一幀呼叫 update() 和 draw()。
 * 所有房間的視角內容寫在 RoomSetup.cpp 的 build_room_views()。
 * 按 F1 可以開關除錯模式：顯示所有熱點的框框和滑鼠座標，方便對照背景圖調整熱點位置。
 */
class ViewManager
{
public:
	~ViewManager();
	void init();
	void update();
	void draw();

	void add_view(const View &view);
	View *get_view(const std::string &id);
	void go_to(const std::string &id);
	const std::string &current_id() const { return current; }
	// 在主要視角按 Esc 會設成 true，Game 看到就結束遊戲
	bool quit_requested = false;

	// 方便建立視角的小工具
	void add_main_views(const std::string &room, const std::string &room_title, ALLEGRO_COLOR color);
	void add_closeup(const std::string &id, const std::string &title, const std::string &parent, ALLEGRO_COLOR color);
	void add_hotspot(const std::string &view_id, const Hotspot &hotspot);
private:
	std::map<std::string, View> views;
	std::string current;
	bool debug_mode = false;
	ALLEGRO_FONT *big_font = nullptr; // 畫牆上大字用
	// 固定在畫面上的按鈕位置
	Rectangle btn_left, btn_right, btn_back;
};

// 在 RoomSetup.cpp 裡定義所有房間的視角
void build_room_views(ViewManager &VM);

#endif
