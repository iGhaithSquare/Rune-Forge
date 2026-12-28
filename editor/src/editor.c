#include "editor.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "editor_layer.h"
#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#include <unistd.h>
#endif
editor* create_editor(layer_registry* Registry){
    editor* Editor = (editor*)malloc(sizeof(editor));
    Editor->Entity_Registry=NULL;
    Editor->Layer_Registry=Registry;
    Editor->Flags=0;
    return Editor;
}
void load_editor_cfg(editor* E){
    E->CFG.Project_Count=0;
    char editor_path[512];
    get_editor_path(editor_path,sizeof(editor_path));
    char editor_cfg_path[512];
    join_path(editor_cfg_path,sizeof(editor_cfg_path),editor_path,"editor.cfg");
    if(!file_exists(editor_cfg_path))return;
    FILE *f=fopen(editor_cfg_path,"r");
    GAVEN_ASSERT(f,"Couldnt open exsisting editor file");
    char line[512];
    char current_prj_path[512];
    while(fgets(line,sizeof(line),f)){
        if(strncmp(line,"project=",8)==0){
            sscanf(line+8,"%511[^\r\n]",E->CFG.Recent_Projects[E->CFG.Project_Count]);
            normalize_path(E->CFG.Recent_Projects[E->CFG.Project_Count]);
            if(file_exists(E->CFG.Recent_Projects[E->CFG.Project_Count])){
                FILE *g=fopen(E->CFG.Recent_Projects[E->CFG.Project_Count],"r");
                while(fgets(line,sizeof(line),g))
                    if(strncmp(line,"name=",5)==0){
                        strcpy(E->CFG.Recent_Project_Names[E->CFG.Project_Count],line+5);
                        E->CFG.Recent_Project_Names[E->CFG.Project_Count][strcspn(E->CFG.Recent_Project_Names[E->CFG.Project_Count],"\r\n")]=0;
                    }
                fclose(g);
                E->CFG.Project_Count++;
                if(E->CFG.Project_Count==16)
                    break;
            }
        }
    }
    fclose(f);
}
void save_editor_cfg(editor* E){
    char editor_path[512];
    get_editor_path(editor_path,sizeof(editor_path));
    char editor_cfg_path[512];
    join_path(editor_cfg_path,sizeof(editor_cfg_path),editor_path,"editor.cfg");
    FILE *f=fopen(editor_cfg_path,"w");
    GAVEN_ASSERT(f,"Couldnt write to editor file %s",editor_cfg_path);
    for(int i=0;i<E->CFG.Project_Count;i++){
        fprintf(f,"project=%s\n",E->CFG.Recent_Projects[i]);
    }
    fclose(f);
}
void add_recent_project_to_recents(editor* Editor){
    int Count=Editor->CFG.Project_Count;
    int i;
    for(i=0;i<Count;i++)
        if(strcmp(Editor->CFG.Recent_Projects[i],Editor->project_file_path)==0){
            break;
        }
    if(i!=Count){
        memmove(&Editor->CFG.Recent_Projects[1],&Editor->CFG.Recent_Projects[0],(i)*sizeof(Editor->project_file_path));
        memmove(&Editor->CFG.Recent_Project_Names[1],&Editor->CFG.Recent_Project_Names[0],(i)*sizeof(Editor->project_name));
    }
    else{
        if(Count<16)
            Editor->CFG.Project_Count++;
        else Count--;
        memmove(&Editor->CFG.Recent_Projects[1],&Editor->CFG.Recent_Projects[0],(Count)*sizeof(Editor->project_file_path));
        memmove(&Editor->CFG.Recent_Project_Names[1],&Editor->CFG.Recent_Project_Names[0],(Count)*sizeof(Editor->project_name));
    } 
    snprintf(Editor->CFG.Recent_Projects[0],sizeof(Editor->project_file_path),"%s",Editor->project_file_path);
    snprintf(Editor->CFG.Recent_Project_Names[0],sizeof(Editor->project_name),"%s",Editor->project_name);
    save_editor_cfg(Editor);
}
void open_project(editor* Editor,const char* Path){
    snprintf(Editor->project_file_path,sizeof(Editor->project_file_path),"%s",Path);
    normalize_path(Editor->project_file_path);
    FILE* f =fopen(Path,"r");
    if(!f) return;
    char line[512];
    char name[32] ={0};
    char main_scene_path[512] ={0};
    int current_asset_type=0;
    char current_asset_path[512];
    char temp[512],temp2[512];
    snprintf(Editor->project_root_path,sizeof(Editor->project_root_path),"%s",Editor->project_file_path);
    char *Last_Slash=strrchr(Editor->project_root_path,'/');
    if(Last_Slash!=NULL) *Last_Slash='\0';
    #ifdef _WIN32
    GAVEN_ASSERT(SetCurrentDirectoryA(Editor->project_root_path),"Could not set current directory to %s",Editor->project_root_path);
    #else
    GAVEN_ASSERT(chdir(Editor->project_root_path)==0,"Could not set current directory to %s",Editor->project_root_path);

    #endif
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
            load_game_asset(temp2,(asset_type)current_asset_type);
        }
    }
    fclose(f);
    if (temp[0]=='\0')
        return;
    normalize_path(temp);
    join_path(main_scene_path,sizeof(main_scene_path),"assets/",temp);
    snprintf(Editor->project_name,sizeof(Editor->project_name),"%s",name);
    char build_dir[512];
    join_path(build_dir,sizeof(build_dir),Editor->project_root_path,"build");
    if(!check_if_folder_exists(build_dir)){
        char cmake_config_cmd[1024];
        snprintf(cmake_config_cmd,sizeof(cmake_config_cmd),"cmake -S \"%s\" -B \"%s\" -G \"MinGW Makefiles\" -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++",Editor->project_root_path,build_dir);
        system(cmake_config_cmd);
    }
    char cmake_build_cmd[1024];
    snprintf(cmake_build_cmd,sizeof(cmake_build_cmd),"cmake --build \"%s\" --config Debug",build_dir);
    system(cmake_build_cmd);
    poll_dll(Editor);
    Editor->Flags|=1;
    add_recent_project_to_recents(Editor);
    init_input();
    set_main_scene(main_scene_path);
    Editor->Entity_Registry =load_scene(main_scene_path);
    load_game_asset(main_scene_path,ASSET_TYPE_SCENE);
    add_layer(Editor->Layer_Registry,create_editor_layer(Editor));
}

void write_file(const char* Path,const char* Content){
    FILE *f= NULL;
    f=fopen(Path,"w");
    GAVEN_ASSERT(f,"Couldnt create file in %s",Path);
    fputs(Content,f);
    fclose(f);
}

void append_file(const char* Path,const char* Content){
    FILE *f= NULL;
    f=fopen(Path,"a");
    GAVEN_ASSERT(f,"Couldnt create file in %s",Path);
    fputs(Content,f);
    fclose(f);
}

uint8_t get_current_path(char* Buffer,size_t Size){
    #ifdef _WIN32
    DWORD len = GetModuleFileNameA(NULL,Buffer,(DWORD)Size);
    if(len==0||len==Size)
        return 0;
    #else
    ssize_t len=readlink("/proc/self/exe",Buffer,Size-1);
    if(len==-1) return 0;
    Buffer[len]='\0';
    #endif
    return 1;
}
void poll_dll(editor* Editor){
    char dll_old_path[512],dll_path[512],temp_path[512];
    join_path(temp_path,sizeof(temp_path),Editor->project_root_path,"bin");
    #ifdef _WIN32
    snprintf(dll_old_path,sizeof(dll_old_path),"%s/lib%s.dll",temp_path,Editor->project_name);
    snprintf(dll_path,sizeof(dll_path),"%s/Rlib%s.dll",temp_path,Editor->project_name);
    #else
    snprintf(dll_old_path,sizeof(dll_old_path),"%s/lib%s.so",temp_path,Editor->project_name);
    snprintf(dll_path,sizeof(dll_path),"%s/Rlib%s.so",temp_path,Editor->project_name);
    #endif
    void (*game_fn)(void) =NULL;
    if(!file_exists(dll_old_path))
        return;
    #ifdef _WIN32
    Sleep(100);
    HMODULE test_dll=NULL;
    test_dll=LoadLibraryA(dll_old_path);
    #else
    usleep(100*1000);
    void* test_dll=NULL;
    test_dll = dlopen(dll_old_path,RTLD_NOW);
    #endif
    if(!test_dll)
        return;
    if(Editor->Flags&1){
        if(!get_state())
            save_scene(NULL);
        change_update_state(0);
        unload_scene();
        TypeDB_Clear();
    }
    #ifdef _WIN32
    FreeLibrary(test_dll);
    static HMODULE dll=NULL;
    if(dll)
        FreeLibrary(dll);
    #else
    dlclose(test_dll);
    static void* dll=NULL;
    if(dll)
        dlclose(dll);
    #endif
    remove(dll_path);
    rename(dll_old_path,dll_path);
    #ifdef _WIN32
    dll=LoadLibraryA(dll_path);
    game_fn=(void*)GetProcAddress(dll,"game");
    register_types();
    #else
    dll = dlopen(dll_path,RTLD_NOW);
    game_fn=dlsym(dll,"game");
    #endif
    GAVEN_ASSERT(game_fn,"Failed to open game function inside %s",dll_path);
    game_fn();
    if(Editor->Flags&1)
        load_scene(NULL);
}
uint8_t file_exists(const char* Path){
    #ifdef _WIN32
    DWORD attr=GetFileAttributesA(Path);
    return (attr!=INVALID_FILE_ATTRIBUTES&&!(attr&FILE_ATTRIBUTE_DIRECTORY));
    #else
    struct stat buffer;
    return (stat(Path,&buffer)==0);
    #endif
}
void get_editor_path(char* Buffer,size_t Size){
    #ifdef _WIN32
    DWORD Len = GetModuleFileNameA(NULL,Buffer,(DWORD)Size);
    if(Len==0||Len>=Size){
        Buffer[0]='\0';
        GAVEN_WARN("Couldnt get editor path");
        return;
    }
    #else
    ssize_t Len=readlink("/proc/self/exe",Buffer,Size-1);
    
    if(Len==-1||Len>=Size){
        Buffer[0]='\0';
        GAVEN_WARN("Couldnt get editor path");
        return;
    }
    Buffer[Len]='\0';
    #endif
    normalize_path(Buffer);
    char* last =strrchr(Buffer,'/');
    if(last) *last='\0';
}

uint8_t check_if_folder_exists(const char* path){
    #ifdef _WIN32
    DWORD attrs = GetFileAttributesA(path);
    return (attrs != INVALID_FILE_ATTRIBUTES)&&(attrs&FILE_ATTRIBUTE_DIRECTORY);
    #else
    struct stat info;
    return (stat(path,&info)==0)&&(info.st_mode&S_IFDIR);
    #endif
}
void create_new_folder(const char* path){
    if(check_if_folder_exists(path))return;
    #ifdef _WIN32
    CreateDirectoryA(path,NULL);
    #else
    mkdir(path,0755);
    #endif
    GAVEN_ASSERT(check_if_folder_exists(path),"COULD NOT CREATE LOG FOLDER");
}
void copy_file_to_dir(const char* Source,const char* Dir){
    char Destination[512];
    const char *temp=strrchr(Source,'/');
    const char *Name=temp?temp+1:Source;
    join_path(Destination,sizeof(Destination),Dir,Name);
    copy_file(Source,Destination);
}

void copy_file(const char* Source,const char* Destination){
    FILE *src=NULL;
    src=fopen(Source,"rb");
    GAVEN_ASSERT(src,"Couldnt open file %s",Source);
    FILE *dst= NULL;
    dst=fopen(Destination,"wb");
    GAVEN_ASSERT(dst,"Couldnt create file in %s",Destination);
    char Buffer[8192];
    size_t Read;
    while(Read=fread(Buffer,1,sizeof(Buffer),src)){
        fwrite(Buffer,1,Read,dst);
    }
    fclose(src);
    fclose(dst);
}
void copy_dir_to_dir(const char* Source,const char* Destination){
    char Src_Path[1024];
    char Dst_Path[1024];
    char pattern[1024];
    if(!check_if_folder_exists(Destination)) create_new_folder(Destination);
    #ifdef _WIN32
    join_path(pattern,sizeof(pattern),Source,"*");
    WIN32_FIND_DATAA data;
    HANDLE hFind = FindFirstFileA(pattern,&data);
    if(hFind==INVALID_HANDLE_VALUE)
        return;
    do{
        if(strcmp(data.cFileName,".")==0||strcmp(data.cFileName,"..")==0)
            continue;
        join_path(Src_Path,sizeof(Src_Path),Source,data.cFileName);
        join_path(Dst_Path,sizeof(Dst_Path),Destination,data.cFileName);
        if(data.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY){
            copy_dir_to_dir(Src_Path,Dst_Path);
        }
        else{
            copy_file(Src_Path,Dst_Path);
        }

    }while(FindNextFileA(hFind,&data));
    FindClose(hFind);
    #else
    DIR* dir=opendir(Source);
    GAVEN_ASSERT(dir,"Couldnt open the dir %s",Source);
    struct dirent* e;
    while((e=readdir(dir))!=NULL){
        if(strcmp(e->d_name,".")==0||strcmp(e->d_name,"..")==0)
            continue;
        join_path(Src_Path,sizeof(Src_Path),Source,e->d_name);
        join_path(Dst_Path,sizeof(Dst_Path),Destination,e->d_name);
        struct stat st;
        if(stat(Src_Path,&st)==0&&S_ISDIR(st.st_mode)){
            copy_dir_to_dir(Src_Path,Dst_Path);
        }
        else{
            copy_file(Src_Path,Dst_Path);
        }

    };
    closedir(dir);
    #endif
}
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