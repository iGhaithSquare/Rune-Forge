#include "entity.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
typedef struct type_registry{
    type_bucket **Type_Buckets;
    size_t Count;
    size_t Cap;
}type_registry;
static type_registry* g_types= NULL;
type_info* TypeDB_Get(const char* name){
    if(!g_types) return NULL;   
    for (size_t i=0;i<g_types->Count;i++){
        type_info *n=g_types->Type_Buckets[i]->Type;
        if(n&&strcmp(n->Name,name)==0)
            return n; 
    }
    return NULL;
}
void TypeDB_Clear(void){
    if(!g_types||!g_types->Type_Buckets) return;
    for(size_t i=0;i<g_types->Count;i++){
        type_bucket *B=g_types->Type_Buckets[i];
        type_info *T=B->Type;
        if(T&&T->Free_Type)
            T->Free_Type(T);
        B->Type=NULL;
    }
}
void TypeDB_Register(type_info* Type){
    if(!Type||!Type->Name)
        return;
    if(g_types==NULL){
        g_types=(type_registry*)malloc(sizeof(type_registry));
        GAVEN_ASSERT(g_types,"Couldnt allocate memory to type registry");
        g_types->Type_Buckets=(type_bucket**)malloc(sizeof(type_bucket*));
        g_types->Cap=0;
        g_types->Count=0;
    }
    for(size_t i=0;i<g_types->Count;i++){
        type_bucket* B=g_types->Type_Buckets[i];
        if(strcmp(B->Name,Type->Name)==0){
            B->Type=Type;
            Type->Type_Bucket=B;
            return;
        }
    }
    if(g_types->Count>=g_types->Cap){
        g_types->Cap=(g_types->Cap)?g_types->Cap*2:16;
        type_bucket** b_temp =(type_bucket**)realloc(g_types->Type_Buckets,sizeof(type_bucket*)*g_types->Cap);
        GAVEN_ASSERT(b_temp,"Couldnt allocate memory to type");
        g_types->Type_Buckets=b_temp;
    }
    type_bucket* B=malloc(sizeof(type_bucket));
    B->Type=Type;
    B->Name=strdup(Type->Name);
    B->Cap=16;
    B->Count=0;
    B->Entities=(entity**)malloc(sizeof(entity*)*B->Cap);
    GAVEN_ASSERT(B->Entities,"Couldnt allocate memory to type bucket"); 
    Type->Type_Bucket=B;
    g_types->Type_Buckets[g_types->Count++]=B;
}
void Destroy_TypeDB(void){
    if(!g_types) return;
    for(size_t i =0;i<g_types->Count;i++){
        type_bucket* B=g_types->Type_Buckets[i];
        if(B->Type&&B->Type->Free_Type)
            B->Type->Free_Type(B->Type);
        free(B->Entities);
        free((void*)B->Name);
        free(B);
    }
    free(g_types->Type_Buckets);
    free(g_types);
    g_types=NULL;
}

void deserialize_into_entity(const char* path,entity* Entity){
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
    GAVEN_ASSERT(root,"Couldnt deserialize for some reason");
    free(buffer);
    cJSON* obj=cJSON_GetObjectItem(root,"Root");
    if(Entity->Parent==NULL)
        deserialize_entity(obj,Entity);
    else{
        cJSON* children =cJSON_GetObjectItem(obj,"Children");    
        if (children&&cJSON_IsArray(children)){
            int child_count=cJSON_GetArraySize(children);
            for (int i =0;i<child_count;i++){
                cJSON* Child=cJSON_GetArrayItem(children,i);
                deserialize_entity(Child,Entity);
            }
        }
    }
    //todo local and global variables
    cJSON_Delete(root);
}
//todo guard against infinite recursion
entity* begin_create_entity(entity* Parent,const char* Type_Name,const char* Entity_Name,char* Path){
    if(!Type_Name){
        FILE *f = fopen(Path,"r");
        GAVEN_ASSERT(f,"Failed to open file %s",Path);
        size_t cap=0;
        size_t size=0;
        char* buffer=NULL;
        size_t n=0;
        do{
            size+=n;
            if(size>=cap){
                cap=(cap?cap*2:4096);
                char* temp = (char*)realloc(buffer,cap);
                GAVEN_ASSERT(temp,"Failed to allocate memory to read file %s",Path);
                buffer=temp;
            }
        }while((n=fread(buffer+size,1,cap-size,f))>0);
        fclose(f);
        if(size>=cap){
            cap+=1;
            char* temp = (char*)realloc(buffer,cap);
            GAVEN_ASSERT(temp,"Failed to allocate memory to read file %s",Path);
            buffer=temp;
        }
        buffer[size]='\0';
        cJSON *root=cJSON_Parse(buffer);
        GAVEN_ASSERT(root,"Couldnt deserialize for some reason");
        free(buffer);
        cJSON* obj=cJSON_GetObjectItem(root,"Root");
        Type_Name=cJSON_GetObjectItem(obj,"Type")->valuestring;
        if(!Entity_Name) Entity_Name=cJSON_GetObjectItem(obj,"Name")->valuestring;
        entity* e=begin_create_entity(Parent,Type_Name,Entity_Name,Path);
        cJSON_Delete(root);
        return e;
    }
    type_info *type=TypeDB_Get(Type_Name);
    if(!type) return NULL;
    entity *e =(entity*)calloc(1,type->Size);
    e->Children=NULL;
    e->Count=0;
    e->Cap=0;
    GAVEN_ASSERT(e,"Couldnt create entity of type %s",Type_Name);
    e->Type = type;
        e->Type_Name= strdup(Type_Name);
    e->Name = Entity_Name?strdup(Entity_Name):strdup(Type_Name);
    e->Path=Path;
    add_entity_child(Parent,e);
    if (Path)
        deserialize_into_entity(Path,e);
    while(type){
        type_bucket* B=type->Type_Bucket;
        if(B->Count>=B->Cap){
            B->Cap*=2;
            entity** temp = (entity**)realloc(B->Entities,sizeof(entity*)*B->Cap);
            GAVEN_ASSERT(temp,"Failed to allocate memory to entity type bucket");
            B->Entities=temp;
        }
        B->Entities[B->Count++]=e;
        type=type->Parent;
    }
    return e;
}

void add_entity_child(entity* Parent,entity* Child){
    if(!Child||!Parent||Child->Parent==Parent) return;
    if(Parent->Count>=Parent->Cap){
        Parent->Cap=(Parent->Cap?Parent->Cap*2:2);
        entity** temp=(entity**)realloc(Parent->Children,sizeof(entity*)*Parent->Cap);
        GAVEN_ASSERT(temp,"Failed to allocate memory to entities registry");
        Parent->Children=temp;
    }
    Child->ID=Parent->Count;
    Child->Parent=Parent;
    Parent->Children[Parent->Count++]=Child;
}

void free_child(entity *Parent,entity *Entity){
    if(!Entity)
        return;
    if(Parent){
        if(Entity->ID>=Parent->Count){
            GAVEN_WARN("Entity is not in registry");
            return;
        }
        Parent->Count--;
        Parent->Children[Entity->ID]=Parent->Children[Parent->Count];
        Parent->Children[Entity->ID]->ID=Entity->ID;
        Parent->Children[Parent->Count]=NULL;
    }
    if(Entity->Children){
        while(Entity->Children[0]){
            free_child(Entity,Entity->Children[0]);
        }
        free(Entity->Children);
    }
    if(Entity->Path)
        free(Entity->Path);
    free(Entity->Name);
    
    type_info* T=Entity->Type;
    if(T&&T->Destroy){
        T->Destroy(Entity);
    }
    free(Entity->Type_Name);
    while(T){
        type_bucket* B=T->Type_Bucket;
        size_t i;
        GAVEN_ASSERT(B->Count,"trying to remove an entity from an empty bucket");
        for(i=B->Count;i>0;i--)
            if(B->Entities[i-1]==Entity)
                break;
        GAVEN_ASSERT(i,"trying to remove an entity from a bucket that doesnt contain it");
        i--;
        B->Entities[i]=B->Entities[B->Count-1];
        B->Entities[B->Count-1]=NULL;
        B->Count--;
        T=T->Parent;
    }
    free(Entity);
    Entity=NULL;
}


uint8_t poll_entity(entity* Self){
    size_t i;
    uint8_t Check=0;
    for(i=0;i<Self->Count;i++){
        entity* E = Self->Children[i];
        if(!TypeDB_Get(E->Type_Name)){
            free_child(Self,E);
            Check=1;
            E = Self->Children[i];
            if(!E) break;
        }
        type_info* Type=E->Type;
        if(!Type) continue;
        type_info* Parent_Type=Type->Parent;
        while(Parent_Type){
            if(Parent_Type->Poll)
                Parent_Type->Poll(E);
            Parent_Type=Parent_Type->Parent;
        };
        if(Type->Poll)
            Type->Poll(E);
        Check |= poll_entity(E);
    }
    return Check;
}
void update_entity(entity * Self,double deltaTime){
    size_t i;
    for(i=0;i<Self->Count;i++){
        entity* E = Self->Children[i];
        if(!TypeDB_Get(E->Type_Name)){
            continue;
        }
        type_info* Type=E->Type;
        if(!Type) continue;
        type_info* Parent_Type=Type->Parent;
        while(Parent_Type){
            if(Parent_Type->Update)
                Parent_Type->Update(E,deltaTime);
            Parent_Type=Parent_Type->Parent;
        };
        if(Type->Update)
            Type->Update(E,deltaTime);
        update_entity(E,deltaTime);
    }
}

void entity_on_event(entity* Self,event *Event){
    size_t i;
    for(i=0;i<Self->Count;i++){
        entity* E = Self->Children[i];
        if(!TypeDB_Get(E->Type_Name)){
            continue;
        }
        type_info* Type=E->Type;
        if(!Type) continue;
        type_info* Parent_Type=Type->Parent;
        while(Parent_Type){
            if(Parent_Type->OnEvent)
                Parent_Type->OnEvent(E,Event);
            Parent_Type=Parent_Type->Parent;
        } 
        if(Type->OnEvent)
            Type->OnEvent(E,Event);
        entity_on_event(E,Event);
    }
}
void render_entity(entity* Self){
    size_t i;
    for(i=0;i<Self->Count;i++){
        entity* E = Self->Children[i];
        if(!TypeDB_Get(E->Type_Name)){
            continue;
        }
        type_info* Type=E->Type;
        if(!Type) continue;
        type_info* Parent_Type=Type->Parent;
        while(Parent_Type){
            if(Parent_Type->Render)
                Parent_Type->Render(E);
            Parent_Type=Parent_Type->Parent;
        }
        if(Type->Render)
            Type->Render(E);
        render_entity(E);
    }
}
type_bucket** Get_Entity_Types(size_t* Count){
    if(!g_types) return NULL;
    *Count=g_types->Count;
    return g_types->Type_Buckets;
}
entity* get_child(entity* Self,size_t id){
    if(id>=Self->Count) return NULL;
    return Self->Children[id];
}
void end_create_entity(entity* E){
    if(E->Type->Create)
        E->Type->Create(E);
}
entity* deserialize_entity(cJSON* root, entity* Parent){
    cJSON* type_item =cJSON_GetObjectItem(root,"Type");
    cJSON* name_item =cJSON_GetObjectItem(root,"Name");
    cJSON* path_item =cJSON_GetObjectItem(root,"Path");
    if(!type_item||!name_item||!path_item) return NULL;
    char* Path =path_item->valuestring[0]?strdup(path_item->valuestring):NULL;
    entity* E=begin_create_entity(Parent,type_item->valuestring,name_item->valuestring,Path);
    type_info *t =E->Type;
    while(t){
        for(size_t i=0;i<t->Property_Count;i++){
            property_info* p=&t->Properties[i];
            cJSON* item = cJSON_GetObjectItem(root,p->Name);
            if(!item) continue;
            void *field=(char*)E+p->Usage;
            switch(p->Type){
                case PROPERTY_TYPE_INT: *(int*)field=item->valueint; break;
                case PROPERTY_TYPE_FLOAT: *(float*)field=(float)item->valuedouble; break;
                case PROPERTY_TYPE_STRING:  
                    char** str=(char**)field;
                    char* value=cJSON_IsString(item)?item->valuestring:"";
                    *str=strdup(value);
                    GAVEN_ASSERT(*str,"Couldnt allocate memory to property type %s",p->Name);
                    break;
                case PROPERTY_TYPE_DOUBLE: *(double*)field=item->valuedouble; break;
                case PROPERTY_TYPE_SIZET:   *(size_t*)field=(size_t)item->valuedouble; break;
                default: GAVEN_ASSERT(0,"Unsupported property type for deserialization");
            }
        }
        t=t->Parent;
    }
    cJSON* children =cJSON_GetObjectItem(root,"Children");
    if (children&&cJSON_IsArray(children)){
        int child_count=cJSON_GetArraySize(children);
        for (int i =0;i<child_count;i++){
            cJSON* Child=cJSON_GetArrayItem(children,i);
            deserialize_entity(Child,E);
        }
    }
    end_create_entity(E);
    return E;
}