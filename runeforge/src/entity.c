#include "entity_registry.h"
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


void resize_hashtable(entity_registry* Registry){
    size_t New_Cap,i,gId,lId;
    struct entity_hash_slot* Global,*Local,*oGlobal=Registry->global_Hash,*oLocal=Registry->local_Hash;
    New_Cap=2*Registry->Cap;
    Global=calloc(New_Cap,sizeof(struct entity_hash_slot));
    GAVEN_ASSERT(Global,"Failed to allocate memory to entity registry hashtable");
    Local=calloc(New_Cap,sizeof(struct entity_hash_slot));
    GAVEN_ASSERT(Local,"Failed to allocate memory to entity registry hashtable");
    for(i=0;i<Registry->Cap;i++){
        if(oGlobal[i].State==1){
            gId=oGlobal[i].Entity->Global_ID;
            gId&=New_Cap-1;
            while(Global[gId].State==1)
                gId=(gId==New_Cap-1)?0:gId+1;
            Global[gId].Entity=oGlobal[i].Entity;
            Global[gId].State=1;
        }
        if(oLocal[i].State==1){
            lId=oLocal[i].Entity->Local_ID;
            lId&=New_Cap-1;
            while(Local[lId].State==1)
                lId=(lId==New_Cap-1)?0:lId+1;
            Local[lId].Entity=oLocal[i].Entity;
            Local[lId].State=1;
        }
    }
    free(Registry->global_Hash);
    free(Registry->local_Hash);
    Registry->global_Hash=Global;
    Registry->local_Hash=Local;
    Registry->Count-=Registry->Deleted;
    Registry->Deleted=0;
    Registry->Cap=New_Cap;
}
void add_entity_to_hashtable(entity* Entity){
    entity_registry* Reg=Entity->Registry;
    size_t gId,lId;
    struct entity_hash_slot* Global,*Local;
    if(Reg->Count==Reg->Cap)
        resize_hashtable(Reg);
    Global=Reg->global_Hash;
    Local=Reg->local_Hash;
    gId=Entity->Global_ID&(Reg->Cap-1);
    lId=Entity->Local_ID&(Reg->Cap-1);
    while(Global[gId].State!=0)
        gId=(gId==Reg->Cap-1)?0:gId+1;
    while(Local[lId].State!=0)
        lId=(lId==Reg->Cap-1)?0:lId+1;
    Global[gId].Entity=Local[lId].Entity=Entity;
    Global[gId].State=Local[lId].State=1;
    Reg->Count++;
}
void remove_entity_from_hashtable(entity_registry* Registry,size_t ID){
    size_t i,Index=ID&(Registry->Cap-1);
    entity* E=NULL;
    struct entity_hash_slot* H=(Registry->global_Hash);
    for(i=0;i<Registry->Count;i++){
        if(H[Index].State==0)
            return;
        if(H[Index].State==1&&H[Index].Entity->Global_ID==ID){
            E=H[Index].Entity;
            H[Index].State=2;
            break;
        }
        Index=(Index==Registry->Cap-1)?0:Index+1;
    }
    if(E==NULL){
        GAVEN_WARN("COULDNT FIND ENTITY OF ID: %zu", ID);
        return;
    }
    H=Registry->local_Hash;
    Index=E->Local_ID&(Registry->Cap-1);
    for(i=0;i<Registry->Count;i++){
        if(H[Index].State==1&&H[Index].Entity==E){
            H[Index].State=2;
            break;
        }
        Index=(Index==Registry->Cap-1)?0:Index+1;
    }
    Registry->Deleted++;
}
entity* get_entity_global_id(entity_registry* Registry,size_t ID){
    size_t i,Index=ID&(Registry->Cap-1);
    struct entity_hash_slot* H=(Registry->global_Hash);
    for(i=0;i<Registry->Count;i++){
        if(H[Index].State==0)
            return NULL;
        if(H[Index].State==1&&H[Index].Entity->Global_ID==ID)
            return H[Index].Entity;
        Index=(Index==Registry->Cap-1)?0:Index+1;
    }
    return NULL;
}
entity* get_entity_local_id(entity_registry* Registry,entity* Parent,size_t ID){
    size_t i,Index=ID&(Registry->Cap-1);
    struct entity_hash_slot* H=(Registry->local_Hash);
    entity* E,*P;
    for(i=0;i<Registry->Count;i++){
        if(H[Index].State==0)
            return NULL;
        E=H[Index].Entity;
        if(H[Index].State==1&&E->Local_ID==ID){
            P=E->Parent;
            while(P&&P!=Parent&&P->Path==NULL)
                P=P->Parent;
            if(P==Parent) return E;
        }
        Index=(Index==Registry->Cap-1)?0:Index+1;
    }
    return NULL;
}


void deserialize_into_entity(const char* path,entity* Entity){
    FILE *f = fopen(path,"r");
    size_t cap=0;
    size_t size=0;
    char* buffer=NULL;
    size_t n=0;
    type_info* t=Entity->Type;
    GAVEN_ASSERT(f,"Failed to open file %s",path);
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
        deserialize_entity(obj,Entity,NULL,0);
    else{
        cJSON* children =cJSON_GetObjectItem(obj,"Children");    
        if (children&&cJSON_IsArray(children)){
            int child_count=cJSON_GetArraySize(children);
            for (int i =0;i<child_count;i++){
                cJSON* Child=cJSON_GetArrayItem(children,i);
                deserialize_entity(Child,Entity,NULL,1);
            }
        }
    }
    
    while(t){
        for(size_t i=0;i<t->Local_Property_Count;i++){
            property_info* p=&t->Local_Properties[i];
            cJSON* item = cJSON_GetObjectItem(obj,p->Name);
            if(!item) continue;
            void *field=(char*)Entity+p->Usage;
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
                case PROPERTY_TYPE_ENTITY:
                case PROPERTY_TYPE_SIZET:   *(size_t*)field=item?(size_t)strtoull(item->valuestring,NULL,10):0; break;
                default: GAVEN_ASSERT(0,"Unsupported property type for deserialization");
            }
        }
        t=t->Parent;
    }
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
    e->Path=Path?strdup(Path):NULL;
    e->Registry=Parent?Parent->Registry:NULL;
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
    Child->Parent=Parent;
    Parent->Children[Parent->Count++]=Child;
}

void free_child(entity *Entity){
    size_t i;
    entity* Parent;
    if(!Entity)
        return;
    Parent=Entity->Parent;
    if(Parent){
        for(i=0;i<Parent->Count;i++)
            if(Parent->Children[i]==Entity)
                break;
        if(i!=Parent->Count){
            Parent->Count--;
            Parent->Children[i]=Parent->Children[Parent->Count];
            Parent->Children[Parent->Count]=NULL;
        }
    }
    if(Entity->Registry){
        remove_entity_from_hashtable(Entity->Registry,Entity->Global_ID);
    }
    if(Entity->Children){
        while(Entity->Children[0]){
            free_child(Entity->Children[0]);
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
            free_child(E);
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
void register_entity(entity* E){
    if(E->Global_ID==0){
        do{
            E->Global_ID=random_size_t(&(E->Registry->Seed),1,SIZE_MAX);
        } while(get_entity_global_id(E->Registry,E->Global_ID));
    }
    if(E->Local_ID==0)
        E->Local_ID=E->Global_ID;
    add_entity_to_hashtable(E);
}
entity* deserialize_entity(cJSON* root, entity* Parent,entity_registry *Registry,uint8_t is_local){
    cJSON* type_item =cJSON_GetObjectItem(root,"Type");
    cJSON* name_item =cJSON_GetObjectItem(root,"Name");
    cJSON* path_item =cJSON_GetObjectItem(root,"Path");
    cJSON* id_item =cJSON_GetObjectItem(root,"ID");
    if(!type_item||!name_item||!path_item) return NULL;
    char* Path =path_item->valuestring[0]?path_item->valuestring:NULL;
    entity* E=begin_create_entity(Parent,type_item->valuestring,name_item->valuestring,Path);
    if(Parent==NULL){
        GAVEN_ASSERT(Registry,"Root Node entity needs a pointer towards entity registry");
        E->Registry=Registry;
    }
    if(is_local){
        E->Global_ID=0;
        E->Local_ID=id_item?(size_t)strtoull(id_item->valuestring,NULL,10):0;
    }
    else{
        E->Global_ID=E->Local_ID=id_item?(size_t)strtoull(id_item->valuestring,NULL,10):0;
    }
    type_info *t =E->Type;
    while(t){
        for(size_t i=0;i<t->Global_Property_Count;i++){
            property_info* p=&t->Global_Properties[i];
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
                case PROPERTY_TYPE_ENTITY:
                case PROPERTY_TYPE_SIZET:   *(size_t*)field=item?(size_t)strtoull(item->valuestring,NULL,10):0; break;
                default: GAVEN_ASSERT(0,"Unsupported property type for deserialization");
            }
        }
        t=t->Parent;
    }
    register_entity(E);
    if(!Path){
        cJSON* children =cJSON_GetObjectItem(root,"Children");
        if (children&&cJSON_IsArray(children)){
            int child_count=cJSON_GetArraySize(children);
            for (int i =0;i<child_count;i++){
                cJSON* Child=cJSON_GetArrayItem(children,i);
                deserialize_entity(Child,E,NULL,is_local);
            }
        }
    }
    end_create_entity(E);
    return E;
}
entity* get_entity(size_t ID,entity* Caller){
    entity_registry* Reg;
    if(Caller==NULL||Caller->Registry==NULL) return NULL;
    Reg=Caller->Registry;
    while(Caller!=NULL&&Caller->Path==NULL)
        Caller=Caller->Parent;
    return (Caller==NULL)||(Caller==Reg->Root)?get_entity_global_id(Reg,ID):get_entity_local_id(Reg,Caller,ID);
}


entity* duplicate_entity(entity* E,entity* Parent){
    size_t i=0;
    entity* P;
    type_info* T;
    if(E==NULL&&Parent==NULL)
        return NULL;
    P=begin_create_entity(Parent,E->Type_Name,E->Name,E->Path);
    memcpy((char*)P+sizeof(entity),(char*)E+sizeof(entity),E->Type->Size-sizeof(entity));
    if(!E->Path){
        while(i<E->Count){
            duplicate_entity(E->Children[i],P);
            i++;
        }
    }
    register_entity(P);
    end_create_entity(P);
    return P;
}
void recursive_local_entity_rehashing(entity* Entity,entity* Scene_Root,entity_registry* Registry){
    size_t i;
    if(Entity==NULL) return;
    remove_entity_from_hashtable(Registry,Entity->Global_ID);
    while(get_entity_local_id(Registry,Scene_Root,Entity->Local_ID))
        Entity->Local_ID=random_size_t(&(Registry->Seed),1,SIZE_MAX);
    add_entity_to_hashtable(Entity);
    if(Entity->Path==NULL)
        for(i=0;i<Entity->Count;i++)
            recursive_local_entity_rehashing(Entity->Children[i],Scene_Root,Registry);
}
void reparent_entity(entity* Entity,entity* New_Parent){
    entity *Parent,*P,*Q;
    size_t i;
    if(!Entity||!New_Parent||Entity->Parent==NULL||Entity->Parent==New_Parent||Entity==New_Parent) return;
    Parent=New_Parent;
    while(Parent!=NULL&&Parent->Path==NULL){
        Parent=Parent->Parent;
        if(Parent==Entity) return;
    }
    Q=Entity->Parent;
    for(i=0;i<Q->Count;i++)
        if(Q->Children[i]==Entity)
            break;
    if(i!=Q->Count){
        Q->Count--;
        Q->Children[i]=Q->Children[Q->Count];
        Q->Children[Q->Count]=NULL;
    }
    else return;
    if(Parent!=NULL&&Parent->Parent!=NULL){
        P=Entity->Parent;
        while(P!=NULL&&P->Path==NULL)
            P=P->Parent;    
        add_entity_child(New_Parent,Entity);
        if(P!=Parent){
            recursive_local_entity_rehashing(Entity,Parent,Entity->Registry);
        }
    }
    else
        add_entity_child(New_Parent,Entity);
    Entity->Registry->Version++;
}