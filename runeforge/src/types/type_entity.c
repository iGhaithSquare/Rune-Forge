#include "type_entity.h"
#include <stdlib.h>
static property_info Entity_Props[] = {
    
};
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
        .Properties=Entity_Props,
        .Property_Count=0,
        .Flags=0
    };
    return Type_Entity;
}