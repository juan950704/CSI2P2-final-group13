#include "Item.h"
#include "ViewManager.h"
#include <allegro5/allegro_primitives.h>

void
PickupItem::pick_up(ViewManager &vm) {
	if(taken_) return;
	taken_ = true;
	vm.inventory.add(id_);
	for(const auto &p : places_) vm.set_hotspot_enabled(p.first, id_, false);
	// 放進物品欄時不顯示文字（使用者 2026-12-18 要求）
	on_picked_up(vm);
}

void
PickupItem::draw_icon(const Rectangle &r) const {
	const double m = (r.x2 - r.x1) * 0.2;
	al_draw_filled_rounded_rectangle(r.x1 + m, r.y1 + m, r.x2 - m, r.y2 - m, 6, 6, color_);
}
