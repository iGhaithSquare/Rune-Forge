#include "type_entity.h"
#include <stdlib.h>
static property_info Entity_Props[] = {
    
};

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
        .Properties=Entity_Props,
        .Property_Count=0,
        .Flags=0
    };
    return Type_Entity;
}