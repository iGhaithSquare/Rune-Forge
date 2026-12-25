#include "runeforge.h"
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif

void normalize_path(char *Path){
    #ifdef _WIN32
    int i=0;
    if(Path==NULL) return;
    while(Path[i]!='\0'){
        if(Path[i]=='\\')
            Path[i]='/';
        i++;
    }
    #endif
}
void join_path(char* Output, size_t Size,const char* A, const char* B){
    int len;
    int count=0;
    if(!Output||Size<=0) return;
    len=strlen(A);
    while(B[count]=='/')
        count++;
    if(len>0){
        if(A[len-1]=='/')
            snprintf(Output,Size,"%s%s",A,B+count);
        else
            snprintf(Output,Size,"%s/%s",A,B+count);
    }
    else snprintf(Output,Size,"%s",B+count);
}
void runtime_read_config(const char* Path){
    char Project_File_Path[256];
    char Project_Root_Path[256];
    snprintf(Project_File_Path,sizeof(Project_File_Path),"%s",Path);
    normalize_path(Project_File_Path);
    FILE* f =fopen(Path,"r");
    if(!f) return;
    char line[512];
    char name[32] ={0};
    char main_scene_path[512] ={0};
    int current_asset_type=0;
    char current_asset_path[512];
    char temp[512] ={0};
    char temp2[512];
    snprintf(Project_Root_Path,sizeof(Project_Root_Path),"%s",Project_File_Path);
    char *Last_Slash=strrchr(Project_Root_Path,'/');
    if(Last_Slash!=NULL) *Last_Slash='\0';
    while(fgets(line,sizeof(line),f)){
        if(strncmp(line,"name=",5)==0){
            strcpy(name,line+5);
            name[strcspn(name,"\r\n")]=0;
        }
        else if(strncmp(line,"main_scene=",11)==0){
            strcpy(temp,line+11);
            temp[strcspn(temp,"\r\n")]=0;
        }
        else if(strncmp(line,"asset=",6)==0){
            sscanf(line+6,"%d,%511[^\r\n]",&current_asset_type,current_asset_path);
            normalize_path(current_asset_path);
            join_path(temp2,sizeof(temp2),"assets/",current_asset_path);
            join_path(current_asset_path,sizeof(current_asset_path),Project_Root_Path,temp2);
            load_game_asset(temp2,(asset_type)current_asset_type,current_asset_path);
        }
    }
    fclose(f);
    if (temp[0]=='\0')
        return;
    normalize_path(temp);
    join_path(main_scene_path,sizeof(main_scene_path),"assets/",temp);
    char Full_Scene_Path[512];
    join_path(Full_Scene_Path,sizeof(Full_Scene_Path),Project_Root_Path,main_scene_path);
    char build_dir[512];
    join_path(build_dir,sizeof(build_dir),Project_Root_Path,"build");


    char dll_path[512];
    #ifdef _WIN32
    snprintf(dll_path,sizeof(dll_path),"%s%s%s","Rlib",name,".dll");
    #else
    snprintf(dll_path,sizeof(dll_path),"./%s%s%s","Rlib",name,".so");
    #endif
    void (*game_fn)(void) =NULL;
    #ifdef _WIN32
    HMODULE dll= LoadLibraryA(dll_path);
    GAVEN_ASSERT(dll,"couldnt load %s",dll_path);
    game_fn=(void*)GetProcAddress(dll,"game");
    #else
    void* dll= dlopen(dll_path,RTLD_NOW);
    GAVEN_ASSERT(dll,"couldnt load %s",dll_path);
    game_fn=dlsym(dll,"game");
    #endif
    GAVEN_ASSERT(game_fn,"Failed to open game function inside %s.dll",name);
    game_fn();
    init_input();
    set_main_scene(Full_Scene_Path);
    load_scene(Full_Scene_Path);
    change_update_state(1);
}

int main(int argc, char** argv){
    short game_width = 80;
    short game_height = 24;
    set_window_size(game_width,game_height);
    application* app = runeforge_main();
    runtime_read_config("prj.cfg");
    run_application();
    destroy_application();
    return 1;
}