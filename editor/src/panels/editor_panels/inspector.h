#ifndef INSPECTOR_H
#define INSPECTOR_H
#include "../panel_elements.h"
panel* create_inspector(entity_registry* Registry);
void inspect_entity(entity* Entity,panel* Inspector_Panel);
void inspect_asset(size_t Asset_ID,panel* Inspector_Panel,asset_type Type);
void uninspect_inspector_panel(panel* Inspector_Panel);
#endif