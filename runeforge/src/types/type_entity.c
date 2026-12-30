#include "type_entity.h"
#include <stdlib.h>
//must have equivalent function in the game for the game types
void free_type_entity(type_info* Type){
    free(Type);
}
type_info* create_type_entity(){
    type_info *Type_Entity = malloc(sizeof(type_info));
    *Type_Entity = (type_info){
        .Name= "Entity",
        .Parent= NULL,
        .Size=sizeof(type_entity),
        .Create= NULL,
        .Destroy=NULL,
        .Poll=NULL,
        .Update= NULL,
        .Render=NULL,
        .OnEvent=NULL,
        .Free_Type=free_type_entity,
        .Global_Properties=NULL,
        .Global_Property_Count=0,
        .Local_Properties=NULL,
        .Local_Property_Count=0,
        .Flags=0
    };
    return Type_Entity;
}