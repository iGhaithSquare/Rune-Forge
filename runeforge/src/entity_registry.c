#include "entity_registry.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

entity_registry* create_entity_registry(void){
    entity_registry *Registry = (entity_registry *)malloc(sizeof(entity_registry));
    GAVEN_ASSERT(Registry,"Failed to allocate memory to entity registry");
    Registry->Seed=get_time();
    Registry->Root=begin_create_entity(NULL,"Entity","Root",NULL);
    Registry->Root->Registry=Registry;
    Registry->Cap=128;
    Registry->Count=Registry->Deleted=0;
    Registry->global_Hash=(struct entity_hash_slot*)calloc(Registry->Cap,sizeof(struct entity_hash_slot));
    GAVEN_ASSERT(Registry->global_Hash,"Failed to allocate memory to entity registry hashtable");
    Registry->local_Hash=(struct entity_hash_slot*)calloc(Registry->Cap,sizeof(struct entity_hash_slot));
    GAVEN_ASSERT(Registry->local_Hash,"Failed to allocate memory to entity registry hashtable");
    register_entity(Registry->Root);
    end_create_entity(Registry->Root);
    Registry->Version=0;
    Registry->Path=NULL;
    return Registry;
}
void add_entity_to_registry(entity_registry *Registry,entity *Entity){
    add_entity_child(Registry->Root,Entity);
    Registry->Version++;
}
void free_entity(entity_registry *Registry,entity *Entity){
    free_child(Entity);
    Registry->Version++;
}
void destroy_entity_registry(entity_registry* Self){
    free_child(Self->Root);
    free(Self->global_Hash);
    free(Self->local_Hash);
    free(Self);
    Self=NULL;
}

void unload_entity_registry(entity_registry* Self){
    free_child(Self->Root);
    Self->Count=0;
    Self->Deleted=0;
    memset(Self->global_Hash,0,sizeof(struct entity_hash_slot)*Self->Cap);
    memset(Self->local_Hash,0,sizeof(struct entity_hash_slot)*Self->Cap);
    Self->Root=NULL;
    Self->Version++;
}
void poll_entities(entity_registry* Self){
    if(poll_entity(Self->Root)){
        Self->Version++;
        serialize_entity_registry(Self->Path,Self);

    }
}
void update_entities(entity_registry* Self,double deltaTime){
    update_entity(Self->Root,deltaTime);
}
void entities_on_event(entity_registry* Self,event *Event){
    entity_on_event(Self->Root,Event);
}
void render_entities(entity_registry* Self){
    render_entity(Self->Root);
}
void serialize_entity(cJSON* root, entity* Entity,uint8_t is_Local){
    type_info *t =Entity->Type;
    uint8_t is_root=(Entity->Registry->Root==Entity)?1:0;
    char Buffer[sizeof(size_t)*3+1];
    cJSON_AddStringToObject(root,"Type",Entity->Type->Name);
    cJSON_AddStringToObject(root,"Name",Entity->Name);
    cJSON_AddStringToObject(root,"Path",Entity->Path?Entity->Path:"");
    if(is_Local)
        snprintf(Buffer,sizeof(Buffer),"%zu",Entity->Local_ID);
    else
        snprintf(Buffer,sizeof(Buffer),"%zu",Entity->Global_ID);
    cJSON_AddStringToObject(root,"ID",Buffer);
    while(t){
        if(is_root){
            for(size_t i=0;i<t->Local_Property_Count;i++){
                property_info* p =&t->Local_Properties[i];
                void *field=(char*)Entity+p->Usage;
                switch(p->Type){
                    case PROPERTY_TYPE_INT: cJSON_AddNumberToObject(root,p->Name,(double)*(int*)field); break;
                    case PROPERTY_TYPE_FLOAT: cJSON_AddNumberToObject(root,p->Name,(double)*(float*)field);break;
                    case PROPERTY_TYPE_STRING:  cJSON_AddStringToObject(root,p->Name,*(char**)field);break;
                    case PROPERTY_TYPE_DOUBLE: cJSON_AddNumberToObject(root,p->Name,*(double *)field);break;
                    case PROPERTY_TYPE_ENTITY:
                    case PROPERTY_TYPE_SIZET: snprintf(Buffer,sizeof(Buffer),"%zu",*(size_t*)field); cJSON_AddStringToObject(root,p->Name,Buffer); break;
                    default: GAVEN_ASSERT(0,"Unsupported property type for serialization");
                }
            }
        }
        for(size_t i=0;i<t->Global_Property_Count;i++){
            property_info* p =&t->Global_Properties[i];
            void *field=(char*)Entity+p->Usage;
            switch(p->Type){
                case PROPERTY_TYPE_INT: cJSON_AddNumberToObject(root,p->Name,(double)*(int*)field); break;
                case PROPERTY_TYPE_FLOAT: cJSON_AddNumberToObject(root,p->Name,(double)*(float*)field);break;
                case PROPERTY_TYPE_STRING:  cJSON_AddStringToObject(root,p->Name,*(char**)field);break;
                case PROPERTY_TYPE_DOUBLE: cJSON_AddNumberToObject(root,p->Name,*(double *)field);break;
                case PROPERTY_TYPE_ENTITY:
                case PROPERTY_TYPE_SIZET: snprintf(Buffer,sizeof(Buffer),"%zu",*(size_t*)field); cJSON_AddStringToObject(root,p->Name,Buffer); break;
                default: GAVEN_ASSERT(0,"Unsupported property type for serialization");
            }
        }
        t=t->Parent;
    }
    cJSON* Children=cJSON_CreateArray();
    
    if(!Entity->Path)
        for(size_t i=0;i<Entity->Count;i++){
            cJSON* Child=cJSON_CreateObject();
            serialize_entity(Child,Entity->Children[i],1);
            cJSON_AddItemToArray(Children,Child);
        }
    cJSON_AddItemToObject(root,"Children",Children);
}
void serialize_entity_registry(const char* path,entity_registry* Entity_Registry){
    FILE *f = fopen(path,"w");
    GAVEN_ASSERT(f,"Failed to open file %s",path);
    cJSON* root = cJSON_CreateObject();
    cJSON* obj=cJSON_CreateObject();
    serialize_entity(obj,Entity_Registry->Root,0);
    cJSON_AddItemToObject(root,"Root",obj); 
    char* json_string = cJSON_Print(root);
    fputs(json_string,f);
    fclose(f);
    free(json_string);
    cJSON_Delete(root);
}
void deserialize_entity_registry(const char* path,entity_registry* Entity_Registry){
    FILE *f = fopen(path,"r");
    GAVEN_ASSERT(f,"Failed to open file %s",path);
    size_t cap=0;
    size_t size=0;
    char* buffer=NULL;
    size_t n=0;
    do{
        size+=n;
        if(size>=cap){
            cap=(cap?cap*2:4096);
            char* temp = (char*)realloc(buffer,cap);
            GAVEN_ASSERT(temp,"Failed to allocate memory to read file %s",path);
            buffer=temp;
        }
    }while((n=fread(buffer+size,1,cap-size,f))>0);
    fclose(f);
    if(size>=cap){
        cap+=1;
        char* temp = (char*)realloc(buffer,cap);
        GAVEN_ASSERT(temp,"Failed to allocate memory to read file %s",path);
        buffer=temp;
    }
    buffer[size]='\0';
    cJSON *root=cJSON_Parse(buffer);
    free(buffer);
    cJSON* obj=cJSON_GetObjectItem(root,"Root");
    if(Entity_Registry->Root)
        unload_entity_registry(Entity_Registry);
    Entity_Registry->Root=deserialize_entity(obj,NULL,Entity_Registry,0);
    cJSON_Delete(root);
    Entity_Registry->Version++;
}