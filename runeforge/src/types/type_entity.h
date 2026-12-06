#ifndef ENTITY_TYPE_H
#define ENTITY_TYPE_H
#include "../runeforge_layer.h"
typedef struct type_entity{
    entity Base;
}type_entity;
type_info* create_type_entity();
void free_type_entity(type_info* Type);
#endif