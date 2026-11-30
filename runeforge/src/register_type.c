#include "types/type_sprite.h"
RUNEFORGE_API void register_types(void){
    TypeDB_Register(create_type_entity());
    TypeDB_Register(create_type_entity2d());
    TypeDB_Register(create_type_sprite());
}