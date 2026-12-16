#ifndef INVENTORY_H_INCLUDED
#define INVENTORY_H_INCLUDED

#include <string>
#include <vector>
#include <map>
#include <functional>
#include <allegro5/color.h>
#include "../shapes/Rectangle.h"
#include "../shapes/Point.h"

/**
 * @brief 一種道具的資料（名稱、圖示、特寫視角）。
 */
struct ItemInfo
{
	std::string id;            // 唯一名稱，例如 "scissors"
	std::string name;          // 滑鼠移到格子上時顯示的名稱
	std::string image_path;    // 道具籃格子裡的圖示，空字串就畫佔位用的色塊 + 名稱
	ALLEGRO_COLOR color;       // 沒有圖示時色塊的顏色
	std::string closeup;       // 道具特寫的 view id，空字串表示這個道具沒有特寫
	// 沒有圖示時，可以用這個函式自己畫圖示（參數是格子的範圍）；沒設定就畫色塊 + 名稱
	std::function<void(const Rectangle &r)> icon;
};

/**
 * @brief 工具區（道具籃）：右側欄下半部的格子（2 欄 x 5 列），放玩家撿到的道具。
 * @details 只負責「存了哪些道具、選了哪一個、畫出來」；
 * 點擊的處理（選取、打開特寫、組合、對機關使用）寫在 ViewManager::update()。
 * 同一種道具可以有好幾個（例如電池），每個佔一格。
 */
class Inventory
{
public:
	void init(const Rectangle &area); // area：物品欄在右側欄裡的範圍
	double tooltip_x = 0;             // 道具名稱提示框的右邊界（右側欄左邊一點）
	void draw(const Point &mouse) const;

	// 道具資料：要先 define_item() 才能 add()
	void define_item(const ItemInfo &info);
	const ItemInfo *get_info(const std::string &id) const;

	void add(const std::string &id);
	bool remove(const std::string &id); // 移除一個，沒有就回傳 false
	bool has(const std::string &id) const { return count(id) > 0; }
	int count(const std::string &id) const;
	const std::string &item(int i) const { return items[i]; }

	// 組合：a 和 b（順序不拘）組合時呼叫 fn，道具的增減寫在 fn 裡
	void add_combine(const std::string &a, const std::string &b, std::function<void()> fn);
	bool try_combine(const std::string &a, const std::string &b);

	// 目前選取（拿在手上）的道具，沒有就回傳空字串
	std::string selected_id() const;
	int selected = -1;  // items 的 index，-1 表示沒選

	// 點擊用：滑鼠在道具籃範圍內？在哪一格（回傳 items 的 index，-1 表示空格或不在格子上）
	bool contains(const Point &m) const { return m.overlap(panel); }
	int item_at(const Point &m) const;
	bool on_scroll_up(const Point &m) const { return m.overlap(btn_up); }
	bool on_scroll_down(const Point &m) const { return m.overlap(btn_down); }
	void scroll(int d);

private:
	Rectangle slot_rect(int k) const; // 第 k 個可見格子的位置
	std::map<std::string, ItemInfo> infos;
	std::vector<std::string> items;   // 道具籃裡的道具（依撿到的順序）
	std::map<std::pair<std::string, std::string>, std::function<void()>> combines;
	int first = 0;                    // 捲動：最上面那格顯示 items[first]
	Rectangle panel, btn_up, btn_down;
	double grid_x = 0, grid_y = 0;    // 第一格的左上角
};

#endif
