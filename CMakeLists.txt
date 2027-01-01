cmake_minimum_required(VERSION 3.16)
project(vitadj C)
set(CMAKE_C_STANDARD 99)
# A ogni pubblicazione cambiare questi due numeri, per esempio 0.7 e 01.07 (Vita)
set(DJ_VERSION "0.7")
set(DJ_VERSION_VITA "01.07")
add_compile_definitions(DJ_VERSION="${DJ_VERSION}")
add_executable(vitadj src/main.c src/audio.c src/formats.c src/lang.c src/desktop.c src/record.c src/tonearm.c src/platter.c)
if(PSP)
 # la PSP legge solo MP3, un pezzo alla volta
 set_source_files_properties(src/formats.c PROPERTIES HEADER_FILE_ONLY ON)
endif()
if(VITA OR PSP)
 find_package(SDL2 REQUIRED)
 if(PSP)
  target_link_libraries(vitadj PRIVATE SDL2::SDL2main SDL2_ttf SDL2::SDL2 mpg123 freetype harfbuzz jpeg png bz2 z psprtc m)
 else()
  # SDL2_ttf non e' sempre nel VitaSDK: con -DSDL2_TTF_DIR=cartella si indica dove sta (dentro: include/ e lib/).
  foreach(TTF_DIR ${SDL2_TTF_DIR} $ENV{VITASDK}/arm-vita-eabi)
   if(NOT TTF_LIBRARY AND EXISTS ${TTF_DIR}/lib/libSDL2_ttf.a AND EXISTS ${TTF_DIR}/include/SDL2/SDL_ttf.h)
    set(TTF_LIBRARY ${TTF_DIR}/lib/libSDL2_ttf.a)
    set(TTF_INCLUDE ${TTF_DIR}/include/SDL2)
   endif()
  endforeach()
  if(NOT TTF_LIBRARY)
   message(FATAL_ERROR "Manca SDL2_ttf per Vita: installalo nel VitaSDK o indica la cartella con -DSDL2_TTF_DIR=...")
  endif()
  target_include_directories(vitadj PRIVATE ${TTF_INCLUDE})
  target_link_libraries(vitadj PRIVATE ${TTF_LIBRARY} SDL2::SDL2 mpg123 FLAC vorbisfile vorbis opus ogg freetype jpeg png bz2
   mp3lame curl mbedtls mbedx509 mbedcrypto zstd z ScePower_stub SceAppMgr_stub SceNet_stub SceNetCtl_stub SceSysmodule_stub SceRtc_stub pthread m)
  target_sources(vitadj PRIVATE src/update.c)
  target_compile_definitions(vitadj PRIVATE DJ_UPDATES)
 endif()
 target_compile_options(vitadj PRIVATE -O3 -fno-math-errno -Wall -Wextra -Wpedantic)
else()
 find_package(PkgConfig REQUIRED)
 pkg_check_modules(SDL REQUIRED IMPORTED_TARGET sdl2 SDL2_ttf libmpg123 libjpeg libpng vorbisfile flac opus ogg)
 target_link_libraries(vitadj PRIVATE PkgConfig::SDL m)
 target_compile_options(vitadj PRIVATE -Wall -Wextra -Wpedantic)
 # senza libcurl il programma funziona lo stesso, ma non avvisa delle versioni nuove
 pkg_check_modules(CURL IMPORTED_TARGET libcurl zlib)
 if(CURL_FOUND)
  target_sources(vitadj PRIVATE src/update.c)
  target_compile_definitions(vitadj PRIVATE DJ_UPDATES)
  target_link_libraries(vitadj PRIVATE PkgConfig::CURL)
 endif()
endif()
if(VITA)
 include("$ENV{VITASDK}/share/vita.cmake" REQUIRED)
 # ATTRIBUTE2=12: tutta la memoria che la console puo' dare, per i brani lunghi
 set(VITA_MKSFOEX_FLAGS "${VITA_MKSFOEX_FLAGS} -d ATTRIBUTE2=12")
 vita_create_self(eboot.bin vitadj UNSAFE)
 vita_create_vpk(vitadj.vpk "VITADJ001" eboot.bin NAME "Vita DJ" VERSION "${DJ_VERSION_VITA}"
 FILE assets/icon0.png sce_sys/icon0.png
 FILE vita/certificati.pem certificati.pem
 FILE vita/pic0.png sce_sys/pic0.png
 FILE vita/livearea/bg.png sce_sys/livearea/contents/bg.png
 FILE vita/livearea/startup.png sce_sys/livearea/contents/startup.png
 FILE vita/livearea/template.xml sce_sys/livearea/contents/template.xml
 FILE assets/panel.bmp assets/panel.bmp FILE assets/disc0.bmp assets/disc0.bmp
 FILE assets/disc1.bmp assets/disc1.bmp FILE assets/font.ttf assets/font.ttf
 FILE assets/font-license.txt assets/font-license.txt)
elseif(PSP)
 create_pbp_file(TARGET vitadj TITLE "Vita DJ" ICON_PATH ${CMAKE_SOURCE_DIR}/psp/icon0.png BACKGROUND_PATH ${CMAKE_SOURCE_DIR}/psp/pic1.png)
endif()
