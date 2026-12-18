#include "Inventory.h"
#include "../data/DataCenter.h"
#include "../data/ImageCenter.h"
#include "../data/FontCenter.h"
#include "../Utils.h"
#include <algorithm>
#include <allegro5/allegro_primitives.h>
#include <allegro5/allegro_font.h>

namespace InventorySetting {
	constexpr int slot_size = 80;    // 每格的邊長
	constexpr int slot_gap = 10;     // 格子之間的距離
	constexpr int cols = 2;          // 一列幾格
	constexpr int rows = 4;          // 一次顯示幾列，道具更多時用上下按鈕一次捲一列
	constexpr int visible_slots = cols * rows;
	constexpr int scroll_h = 34;     // 上下捲動按鈕的高
}

void
Inventory::init(const Rectangle &area) {
	using namespace InventorySetting;
	// area：右側欄裡給物品欄的範圍。格子置中排成 cols x rows，最下面一排是上下捲動按鈕
	panel = area;
	const double grid_w = cols * slot_size + (cols - 1) * slot_gap;
	grid_x = area.x1 + (area.x2 - area.x1 - grid_w) / 2;
	grid_y = area.y1 + 10; // 道具離底板上緣留一點距離
	const double by = area.y2 - scroll_h;
	const double mid = (area.x1 + area.x2) / 2;
	btn_up = Rectangle(grid_x, by, mid - slot_gap / 2., area.y2);
	btn_down = Rectangle(mid + slot_gap / 2., by, grid_x + grid_w, area.y2);
	infos.clear();
	combines.clear();
	items.clear();
	selected = -1;
	first = 0;
}

Rectangle
Inventory::slot_rect(int k) const {
	using namespace InventorySetting;
	double x1 = grid_x + (k % cols) * (slot_size + slot_gap), y1 = grid_y + (k / cols) * (slot_size + slot_gap);
	return Rectangle(x1, y1, x1 + slot_size, y1 + slot_size);
}

void
Inventory::define_item(const ItemInfo &info) {
	GAME_ASSERT(infos.count(info.id) == 0, "duplicated item id: %s", info.id.c_str());
	infos[info.id] = info;
}

const ItemInfo *
Inventory::get_info(const std::string &id) const {
	auto it = infos.find(id);
	return it == infos.end() ? nullptr : &it->second;
}

void
Inventory::add(const std::string &id) {
	GAME_ASSERT(get_info(id) != nullptr, "item not defined: %s", id.c_str());
	items.push_back(id);
	// 捲到看得到新道具的位置
	using namespace InventorySetting;
	int last = static_cast<int>(items.size()) - 1;
	while(last >= first + visible_slots) first += cols;
	debug_log("<Inventory> add %s\n", id.c_str());
}

bool
Inventory::remove(const std::string &id) {
	// 優先移除目前選取的那個，否則移除最後撿到的那個
	int idx = -1;
	if(selected >= 0 && items[selected] == id) idx = selected;
	else for(int i = static_cast<int>(items.size()) - 1; i >= 0; --i)
		if(items[i] == id) { idx = i; break; }
	if(idx < 0) return false;
	items.erase(items.begin() + idx);
	if(selected == idx) selected = -1;
	else if(selected > idx) --selected;
	scroll(0);
	debug_log("<Inventory> remove %s\n", id.c_str());
	return true;
}

int
Inventory::count(const std::string &id) const {
	return static_cast<int>(std::count(items.begin(), items.end(), id));
}

void
Inventory::add_combine(const std::string &a, const std::string &b, std::function<void()> fn) {
	combines[std::minmax(a, b)] = fn;
}

bool
Inventory::try_combine(const std::string &a, const std::string &b) {
	auto it = combines.find(std::minmax(a, b));
	if(it == combines.end()) return false;
	// 先複製，因為 fn 裡可能又呼叫 add_combine 改到 combines
	std::function<void()> fn = it->second;
	fn();
	return true;
}

std::string
Inventory::selected_id() const {
	return selected >= 0 ? items[selected] : std::string();
}

int
Inventory::item_at(const Point &m) const {
	using namespace InventorySetting;
	for(int k = 0; k < visible_slots; ++k) {
		int i = first + k;
		if(i < static_cast<int>(items.size()) && m.overlap(slot_rect(k))) return i;
	}
	return -1;
}

void
Inventory::scroll(int d) {
	using namespace InventorySetting;
	// 一次捲一列；d = -1 往上、1 往下、0 只是修正範圍
	int n = static_cast<int>(items.size());
	int total_rows = (n + cols - 1) / cols;
	int max_first = std::max(0, total_rows - rows) * cols;
	first = std::clamp(first + d * cols, 0, max_first);
}

static void
draw_item_icon(const ItemInfo &info, const Rectangle &r) {
	FontCenter *FC = FontCenter::get_instance();
	if(!info.image_path.empty()) {
		ALLEGRO_BITMAP *bmp = ImageCenter::get_instance()->get(info.image_path);
		al_draw_scaled_bitmap(bmp, 0, 0, al_get_bitmap_width(bmp), al_get_bitmap_height(bmp),
			r.x1, r.y1, r.x2 - r.x1, r.y2 - r.y1, 0);
	} else if(info.icon) {
		info.icon(r);
	} else {
		// 還沒有圖：畫色塊和名稱
		al_draw_filled_rounded_rectangle(r.x1 + 4, r.y1 + 4, r.x2 - 4, r.y2 - 4, 6, 6, info.color);
		al_draw_text(FC->caviar_dreams[FontSize::SMALL], al_map_rgb(255, 255, 255),
			r.center_x(), r.center_y() - 6, ALLEGRO_ALIGN_CENTRE, info.name.c_str());
	}
}

void
Inventory::draw(const Point &mouse) const {
	using namespace InventorySetting;
	FontCenter *FC = FontCenter::get_instance();
	const ALLEGRO_COLOR orange = al_map_rgb(230, 140, 0);

	// 上下捲動按鈕：可以捲時才亮
	int n = static_cast<int>(items.size());
	bool can_up = first > 0, can_down = first + visible_slots < n;
	auto draw_scroll = [&](const Rectangle &r, bool up, bool enabled) {
		ALLEGRO_COLOR c = !enabled ? al_map_rgb(90, 90, 90) : (mouse.overlap(r) ? orange : al_map_rgb(0xBE, 0xBE, 0xBE));
		al_draw_filled_rounded_rectangle(r.x1, r.y1, r.x2, r.y2, 6, 6, al_map_rgb(60, 60, 60));
		float cx = r.center_x(), cy = r.center_y(), s = 9;
		if(up) al_draw_filled_triangle(cx, cy - s * 0.7f, cx - s, cy + s * 0.5f, cx + s, cy + s * 0.5f, c);
		else al_draw_filled_triangle(cx, cy + s * 0.7f, cx - s, cy - s * 0.5f, cx + s, cy - s * 0.5f, c);
	};
	draw_scroll(btn_up, true, can_up);
	draw_scroll(btn_down, false, can_down);

	// 物品欄是一整塊底板，道具直接排在裡面（沒有一格一格的框）
	al_draw_filled_rounded_rectangle(panel.x1, panel.y1, panel.x2, btn_up.y1 - 10, 8, 8, al_map_rgb(70, 70, 70));
	int hover = item_at(mouse);
	for(int k = 0; k < visible_slots; ++k) {
		Rectangle r = slot_rect(k);
		int i = first + k;
		if(i < n) {
			const ItemInfo *info = get_info(items[i]);
			draw_item_icon(*info, r);
		}
		if(i == selected) al_draw_rectangle(r.x1, r.y1, r.x2, r.y2, orange, 4);
		else if(i == hover) al_draw_rectangle(r.x1, r.y1, r.x2, r.y2, orange, 2);
	}

	// 滑鼠指到的道具：在格子左邊顯示名稱
	if(hover >= 0 && !get_info(items[hover])->name.empty()) { // 名稱空白的道具（例如冷氣遙控器）不顯示
		Rectangle r = slot_rect(hover - first);
		const std::string &name = get_info(items[hover])->name;
		ALLEGRO_FONT *font = FC->caviar_dreams[FontSize::MEDIUM];
		int tw = al_get_text_width(font, name.c_str()), th = al_get_font_line_height(font);
		float tx2 = tooltip_x, ty = r.center_y() - th / 2.;
		al_draw_filled_rounded_rectangle(tx2 - tw - 16, ty - 4, tx2, ty + th + 4, 6, 6, al_map_rgba(40, 40, 40, 220));
		al_draw_text(font, orange, tx2 - 8, ty, ALLEGRO_ALIGN_RIGHT, name.c_str());
	}

	// 拿在手上的道具：小圖示跟著滑鼠
	if(selected >= 0 && !contains(mouse)) {
		Rectangle r(mouse.x + 10, mouse.y + 10, mouse.x + 50, mouse.y + 50);
		al_draw_filled_rectangle(r.x1, r.y1, r.x2, r.y2, al_map_rgba(40, 40, 40, 160));
		draw_item_icon(*get_info(items[selected]), r);
	}
}
