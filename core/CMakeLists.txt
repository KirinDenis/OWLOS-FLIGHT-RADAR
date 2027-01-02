# portable core as an IDF component. tools/preview builds the same files on PC with MSVC
# the 5" boards and the 7" (config.h GFX_SCALED) have the same fonts half as big again, and one more
if(RADAR_DISPLAY EQUAL 10 OR RADAR_DISPLAY EQUAL 11 OR RADAR_DISPLAY EQUAL 12 OR RADAR_DISPLAY EQUAL 14 OR RADAR_DISPLAY EQUAL 15 OR RADAR_DISPLAY EQUAL 16 OR
   RADAR_DISPLAY EQUAL 17 OR RADAR_DISPLAY EQUAL 18)   # 17: the JC8012P4A1C (chipguyhere). 18: the plain CrowPanel 5.0
    set(FONTS "font_glass_small.c" "font_glass_medium.c" "font_glass_large.c" "font_glass_huge.c" "font_glass_tiny.c")
    if(NOT RADAR_DISPLAY EQUAL 12 AND NOT RADAR_DISPLAY EQUAL 17)   # the big face (config.h RADAR_BIG): its instruments' figures
        list(APPEND FONTS "font_fig.c" "font_fig_s.c" "font_glass_label.c")   # and the radar's labels
    endif()
    if(RADAR_DISPLAY EQUAL 15)   # the tube's side (config.h RADAR_TUBE)
        list(APPEND FONTS "font_side_s.c" "font_side_m.c" "font_side_l.c")
    endif()
else()
    set(FONTS "font_small.c" "font_medium.c" "font_large.c" "font_huge.c")
endif()
# the e-paper boards (5: 4.2", 6: 5.79") draw their own main screen (ui_paper.c) in bold letters
if(RADAR_DISPLAY EQUAL 5 OR RADAR_DISPLAY EQUAL 6)
    list(APPEND FONTS "font_paper_s.c" "font_paper_m.c" "font_paper_l.c" "font_paper_xl.c" "font_paper_xxl.c")   # the weather's clock and big digits
endif()
idf_component_register(SRCS "sky.c" "sea.c" "demo.c" "gfx.c" "font.c" "ui.c" "ui_scope.c" "ui_pages.c" "ui_wifi.c" "paper.c" "ui_paper.c"
                            "ui_about.c" "ui_desk.c" "ui_smalldesk.c" "ui_bigdesk.c" "ui_bigradar.c" "ui_bigsea.c" "ui_bigsix.c" "ui_sea.c" "ui_dome.c" "astro.c" "stars.c" "air.c" "ui_air.c" "desk_icons.c" "ui_weather.c" "wx_parse.c" "wx_alert.c" "qr_site.c" "map.c" "png_decode.c" "watch.c" "light.c" "sun.c" "airlines.c"
                            "tube_side.c" "tube_pages.c" "tube_six.c" "tube_dial.c" "tube_ship.c" "tube_wx.c" "tube_air.c" "tube_sky.c" "tube_left.c" "tube_facts.c"
                            ${FONTS}
                       INCLUDE_DIRS ".")
# -fno-finite-math-only: fast-math alone lets GCC take isnan() as 0 and isfinite() as 1, and a null in an
# Open-Meteo answer (read as NAN) went on as a number: a weather code of 2147483647, a thunderstorm warning
# from nothing (the review of 2026-12-02). the PC preview and the twin had no fast-math and never showed it
target_compile_options(${COMPONENT_LIB} PRIVATE -O2 -ffast-math -fno-finite-math-only)
# the 7" (15) runs its code from the PSRAM in pages of 64 KB, and one page more leaves its apps no memory
# (firmware/CMakeLists.txt). SET, the lists and the keyboard for size, a third less code: the drawing they call
# (gfx.c, the fonts) stays for speed
if(RADAR_DISPLAY EQUAL 15)
    set_source_files_properties("ui_pages.c" PROPERTIES COMPILE_OPTIONS "-Os")
endif()
