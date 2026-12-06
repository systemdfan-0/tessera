# Wayfire грузит плагины через dlopen: любая неразрешённая ссылка ломает загрузку.
# Частая ошибка — заголовок wlroots подключён без extern "C" (нужно включать
# <wayfire/nonstd/wlroots-full.hpp>), тогда имя функции wlr_* получается
# C++-манглированным (_Z..wlr_...) и в libwlroots его нет.
execute_process(COMMAND "${NM}" -D --undefined-only "${PLUGIN}"
                OUTPUT_VARIABLE out RESULT_VARIABLE rc)
if(NOT rc EQUAL 0)
    message(FATAL_ERROR "nm failed on ${PLUGIN}")
endif()
string(REGEX MATCHALL "_Z[0-9]+wlr_[A-Za-z0-9_]+" bad "${out}")
if(bad)
    message(FATAL_ERROR "C++-mangled wlroots symbols in ${PLUGIN}: ${bad}")
endif()
message(STATUS "OK: no mangled wlroots symbols in ${PLUGIN}")
