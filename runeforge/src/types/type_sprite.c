#include "type_sprite.h"
#include <stdlib.h>
void type_sprite_render(entity* self){    
    type_sprite* Sprite=(type_sprite*)self;
    sprite S=get_game_sprite(Sprite->SpriteID);
    if(S.Data)
        draw_game_sprite(S,(short)Sprite->Base.X,(short)Sprite->Base.Y,(short)Sprite->Base.Z);
}
static property_info Sprite_Props[] = {
    {"Sprite",PROPERTY_TYPE_SIZET,offsetof(type_sprite,SpriteID),NULL,NULL,NULL},
};

type_info* create_type_sprite(){
    type_info *Type_Sprite = malloc(sizeof(type_info));
    *Type_Sprite = (type_info){
        .Name= "Sprite",
        .Parent= TypeDB_Get("Entity2D"),
        .Size=sizeof(type_sprite),
        .Create= NULL,
        .Destroy=NULL,
        .Poll=NULL,
        .Update= NULL,
        .Render=type_sprite_render,
        .OnEvent=NULL,
        .Free_Type=free_type_entity,
        .Global_Properties=Sprite_Props,
        .Global_Property_Count=1,
        .Local_Properties=NULL,
        .Local_Property_Count=0,
        .Flags=0
    };
    return Type_Sprite;
}