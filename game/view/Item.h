#ifndef ITEM_H_INCLUDED
#define ITEM_H_INCLUDED

#include <string>
#include <vector>
#include <utility>
#include <allegro5/color.h>
#include "../shapes/Rectangle.h"

class ViewManager;

/**
 * @brief 可以撿的道具（基底類別）：放在房間裡，點了就撿進物品欄；之後可以從物品欄拖出來對機關使用。
 * @details 新增一種道具的步驟：
 *   1. 繼承 PickupItem，建構子給 id、名稱、顏色。
 *   2. 需要的話覆寫：
 *        draw_icon()      物品欄格子裡的圖示（不覆寫就畫色塊）
 *        draws_itself()   回傳 true 表示房間裡的樣子由這個類別畫（draw_in_room）；
 *                         回傳 false（預設）表示房間的其他程式已經畫好了（例如層架上的 USB），熱點只負責點擊
 *        draw_in_room()   房間裡的樣子（draws_itself() 回傳 true 時才會用到）
 *        on_picked_up()   撿起來之後要額外做的事（例如讓層架不要再畫這個 USB）
 *   3. 在 build_room_views() 裡 new 一個，用 place() 放進一個或好幾個視角（同一個東西在兩個視角都看得到時），
 *      再交給 ViewManager::add_item()。
 * 使用道具：機關的熱點設 Hotspot::on_use，玩家把道具從物品欄拖到熱點上放開（或點道具再點熱點）就會呼叫它。
 */
class PickupItem
{
public:
	PickupItem(const std::string &id, const std::string &name, ALLEGRO_COLOR color)
		: id_(id), name_(name), color_(color) {}
	virtual ~PickupItem() = default;

	const std::string &id() const { return id_; }
	const std::string &name() const { return name_; }
	ALLEGRO_COLOR color() const { return color_; }
	bool taken() const { return taken_; }

	// 放進房間：在 view_id 這個視角，點 area 這塊範圍就會撿起來。可以呼叫好幾次（好幾個視角都看得到）
	void place(const std::string &view_id, const Rectangle &area) { places_.emplace_back(view_id, area); }
	const std::vector<std::pair<std::string, Rectangle>> &places() const { return places_; }

	// 撿起來：放進物品欄、所有視角的熱點都關掉、顯示 "Got: 名稱"，再呼叫 on_picked_up()（ViewManager 呼叫）
	void pick_up(ViewManager &vm);

	virtual void draw_icon(const Rectangle &r) const;
	virtual bool draws_itself() const { return false; }
	virtual void draw_in_room(const ViewManager &, const std::string & /*view_id*/, const Rectangle & /*area*/) const {}

protected:
	virtual void on_picked_up(ViewManager &) {}

private:
	std::string id_, name_;
	ALLEGRO_COLOR color_;
	bool taken_ = false;
	std::vector<std::pair<std::string, Rectangle>> places_;
};

#endif
