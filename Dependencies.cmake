include(FetchContent)
#todo: update to latest runewall and add a translation layer for runewall, gaven, and cjson.
FetchContent_Declare(
    runewall
    GIT_REPOSITORY https://github.com/iGhaithSquare/Rune-Wall
    GIT_TAG 440df5d29a0012201bfacaa16c3b96d442582411
)
FetchContent_MakeAvailable(runewall)

