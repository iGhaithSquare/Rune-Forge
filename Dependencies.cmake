include(FetchContent)
#todo: update to latest runewall and add a translation layer for runewall, gaven, and cjson.
FetchContent_Declare(
    runewall
    GIT_REPOSITORY https://github.com/iGhaithSquare/Rune-Wall
    GIT_TAG 446029a89f02322328195e3b90e388cb47674986
)
FetchContent_MakeAvailable(runewall)

