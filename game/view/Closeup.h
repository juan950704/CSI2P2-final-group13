#ifndef CLOSEUP_H_INCLUDED
#define CLOSEUP_H_INCLUDED

#include <string>
#include "../shapes/Rectangle.h"
#include "../shapes/Point.h"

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
	// 在場景裡點擊時呼叫，m 是滑鼠位置；回傳 true 表示關掉特寫。預設：點任何地方都關掉
	virtual bool on_click(const Point &m) { (void)m; return true; }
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
 * @brief 魔術方塊（含電池座）的特寫：不管從第 1 面還是第 2 面、點方塊還是電池座，都是這一張。
 * @details 角度照第 2 面看層架的樣子再加一點俯視：方塊正面是發射雷射的藍色面（中間有雷射口），
 * 右側紅色、頂面白色；電池座直立在方塊左後方，右邊被方塊擋住一點。
 */
class RubikCloseup : public Closeup
{
protected:
	void draw_content() override;
};

#endif
