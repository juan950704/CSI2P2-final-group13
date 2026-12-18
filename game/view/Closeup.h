#ifndef CLOSEUP_H_INCLUDED
#define CLOSEUP_H_INCLUDED

#include <string>
#include <functional>
#include "../shapes/Rectangle.h"
#include "../shapes/Point.h"
#include <allegro5/color.h>

class ViewManager;

/**
 * @brief 跳出式特寫的基底類別：點場景裡的東西時，在畫面中間跳出一個框，把東西放大畫在框裡。
 * @details 要做新的特寫：
 *   1. 繼承 Closeup，寫 draw_content()（框裡要畫什麼，用 panel() 取得框的範圍）。
 *   2. 想改框的大小或外觀就覆寫 compute_panel() / draw_frame()；想在特寫裡互動就覆寫 on_click()。
 *   3. 在 RoomSetup.cpp 用 VM.add_popup("名字", std::make_unique<你的類別>(...)) 登記，
 *      再把要能打開它的熱點設 hotspot.zoom = "名字"。好幾個熱點（甚至不同視角的）可以打開同一個特寫。
 * 打開時在場景裡點一下、按 Esc 或下方向鍵就會關掉（on_click() 回傳 true 的話）。
 */
class Closeup
{
public:
	virtual ~Closeup() = default;
	// 每次打開時呼叫，可以用來重設狀態；預設什麼都不做
	virtual void on_open() {}
	// 每次關掉時呼叫（點外面、換視角、打開別的特寫都算），可以用來把暫時放上去的東西收回；預設什麼都不做
	virtual void on_close() {}
	// 在場景裡點擊時呼叫，m 是滑鼠位置；回傳 true 表示關掉特寫。預設：點任何地方都關掉
	virtual bool on_click(const Point &m) { (void)m; return true; }
	// 手上拿著道具 item_id 點特寫框裡面時呼叫（框外面還是走 on_click）；回傳 true 表示道具用掉了（會放下），
	// false 會顯示 "Nothing happens."。預設：這個特寫不能用道具
	virtual bool on_use(const Point &m, const std::string &item_id) { (void)m; (void)item_id; return false; }
	// 畫整個特寫：先算框的位置，再畫框、畫內容（子類別通常不用改這個）
	void draw(const Rectangle &scene);
	// 框在畫面上的範圍（draw() 時算好）
	const Rectangle &panel() const { return panel_area; }

protected:
	// 框的範圍：預設是場景正中間，寬 60%、高 66%（照數字板的示意圖）
	virtual Rectangle compute_panel(const Rectangle &scene) const;
	// 框的外觀：預設白底、黑色粗框、圓角
	virtual void draw_frame() const;
	// 框裡的內容：每個特寫都要自己寫
	virtual void draw_content() = 0;

private:
	Rectangle panel_area;
};

/**
 * @brief 把房間某個視角裡的一組熱點（Hotspot::zoom 等於 group 的那些）原樣放大畫在框裡。
 * @details 數字板（魔方陣櫃子）用這個：櫃子、九格、兩個提示方塊的 zoom 都是 "magic"，就會一起被放大。
 */
class HotspotGroupCloseup : public Closeup
{
public:
	HotspotGroupCloseup(ViewManager &vm, const std::string &view_id, const std::string &group)
		: vm(vm), view_id(view_id), group(group) {}

protected:
	void draw_content() override;

private:
	ViewManager &vm;
	std::string view_id, group;
};

/**
 * @brief 魔方類特寫的共用基底：提供畫一顆大魔方（正面、右側面、頂面，可以有雷射口）的工具。
 * @details 魔方的特寫都繼承這個類別，只要決定魔方和電池座擺哪裡、什麼顏色。
 */
class CubeCloseup : public Closeup
{
protected:
	// 畫一顆魔方：f0 是正面左上角，S 是正面邊長，o 是從正面到背面的偏移（往右上，y 越負越俯視）
	// front / side 是正面、右側面的顏色（頂面固定白色），hole_front / hole_side：那一面正中間有沒有雷射口
	static void draw_cube(const Point &f0, double S, const Point &o, ALLEGRO_COLOR front, ALLEGRO_COLOR side,
		bool hole_front, bool hole_side);
};

/**
 * @brief 第一顆魔方（隔間一東北角，含電池座）的特寫：第 1、2 面不管點方塊還是電池座，都是這一張。
 * @details 角度照第 2 面看層架的樣子再加一點俯視：方塊正面是發射雷射的藍色面（中間有雷射口），
 * 右側紅色、頂面白色；電池座直立在方塊左後方，右邊被方塊擋住一點。
 */
class RubikCloseup : public CubeCloseup
{
public:
	// use_on_holder：拿著道具點特寫裡的電池座時呼叫（參數是道具 id），回傳 true 表示道具用掉了；遊戲邏輯寫在 RoomSetup.cpp
	// take_from_holder：手上沒拿東西點電池座時呼叫（參數是格子 0），把電池拆下來（使用者 2026-12-18 要求電池座要能拆卸）
	RubikCloseup(ViewManager &vm, std::function<bool(const std::string &)> use_on_holder, std::function<void(int)> take_from_holder = nullptr)
		: vm(vm), use_on_holder(use_on_holder), take_from_holder(take_from_holder) {}
	bool on_use(const Point &m, const std::string &item_id) override {
		return m.overlap(holder_rect) && use_on_holder && use_on_holder(item_id);
	}
	bool on_click(const Point &m) override {
		if(take_from_holder && m.overlap(holder_rect)) { take_from_holder(0); return false; }
		return true;
	}
protected:
	void draw_content() override;
private:
	ViewManager &vm;
	std::function<bool(const std::string &)> use_on_holder;
	std::function<void(int)> take_from_holder;
	Rectangle holder_rect; // 特寫裡電池座正面的範圍（draw_content 時算好）
};

/**
 * @brief 第二顆魔方（隔間二東南角）和牆上兩格電池座的特寫：第 6、7 面不管點魔方還是電池座，都是這一張。
 * @details 角度照第 7 面看層架的樣子再加一點俯視：正面紅色、右側綠色，兩面都有雷射口；
 * 兩格電池座掛在左上方的牆上，有電線接到魔方。
 */
class Rubik2Closeup : public CubeCloseup
{
public:
	// use_on_holder：拿著道具點特寫裡的兩格電池座時呼叫（參數是道具 id），回傳 true 表示道具用掉了；遊戲邏輯寫在 RoomSetup.cpp
	// take_from_holder：手上沒拿東西點電池座時呼叫（參數 0 = 左格、1 = 右格），把那格的電池拆下來
	Rubik2Closeup(ViewManager &vm, std::function<bool(const std::string &)> use_on_holder, std::function<void(int)> take_from_holder = nullptr)
		: vm(vm), use_on_holder(use_on_holder), take_from_holder(take_from_holder) {}
	bool on_use(const Point &m, const std::string &item_id) override {
		return m.overlap(holder_rect) && use_on_holder && use_on_holder(item_id);
	}
	bool on_click(const Point &m) override {
		if(take_from_holder && m.overlap(holder_rect)) { take_from_holder(m.x < holder_split_x ? 0 : 1); return false; }
		return true;
	}
protected:
	void draw_content() override;
private:
	ViewManager &vm;
	std::function<bool(const std::string &)> use_on_holder;
	std::function<void(int)> take_from_holder;
	Rectangle holder_rect;
	double holder_split_x = 0; // 左右兩格的分界（draw_content 時算好）
};

#endif
