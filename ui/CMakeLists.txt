# cc_ui: Qt Widgets layer (theme, shell, instrument views, routine workspace). Depends on cc_core and the
# generated headers; the app target is the only thing above it.
set(CC_UI_SOURCES
    theme/theme.h
    theme/theme.cpp
    theme/palette.cpp
    theme/style.h
    theme/style.cpp
    theme/icons.h
    theme/icons.cpp
    theme/divider.h
    theme/divider.cpp
    theme/ink.h
    theme/ink.cpp
    theme/segmentframe.h
    theme/segmentframe.cpp
    shell/apppaths.h
    shell/apppaths.cpp
    shell/errortext.h
    shell/errortext.cpp
    shell/settings.h
    shell/settings.cpp
    shell/actionregistry.h
    shell/actionregistry.cpp
    shell/panelframe.h
    shell/panelframe.cpp
    shell/contentlayer.h
    shell/contentlayer.cpp
    shell/keymap.h
    shell/keymap.cpp
    shell/commandpalette.h
    shell/commandpalette.cpp
    shell/shell.h
    shell/shell.cpp
    shell/shellmenus.cpp
    shell/shelleditor.cpp
    shell/shellproject.cpp
    copy/projectsession.h
    copy/projectsession.cpp
    copy/audiotrackview.h
    copy/audiotrackview.cpp
    copy/copybottomdock.h
    copy/copybottomdock.cpp
    shell/shellcopydock.cpp
    shell/shellcopyinspector.cpp
    shell/shelldrop.cpp
    shell/shellpredict.cpp
    shell/shellkeypredict.cpp
    shell/shellnotepredict.cpp
    shell/shellchordpredict.cpp
    copy/noteroll.h
    copy/noteroll.cpp
    copy/modelfiles.h
    copy/modelfiles.cpp
    copy/beatgrid.h
    copy/beatgrid.cpp
    copy/copyrecorder.h
    copy/copyrecorder.cpp
    copy/stages.h
    copy/copystatsmodel.h
    copy/copystatsmodel.cpp
    copy/copystatspanel.h
    copy/copystatspanel.cpp
    video/videodecoder.h
    video/videodecoder.cpp
    video/videopanel.h
    video/videopanel.cpp
    shell/shellvideo.cpp
    copy/stemmixer.h
    copy/stemmixer.cpp
    shell/shellstems.cpp
    shell/shellpredictcache.cpp
    shell/shellmisc.cpp
    shell/shellclipboard.cpp
    shell/shellprint.cpp
    shell/shelleditorextras.cpp
    copy/copyinspector.h
    copy/copyinspector.cpp
    audio/audioservice.h
    audio/audioservice.cpp
    audio/audioservice_copy.cpp
    jobs/jobservice.h
    jobs/jobservice.cpp
    shell/jobschip.h
    shell/jobschip.cpp
    score/svgpath.h
    score/svgpath.cpp
    score/qtdevicecontext.h
    score/qtdevicecontext.cpp
    score/scoregeometry.h
    score/scoregeometry.cpp
    score/scoredocument.h
    score/scoredocument.cpp
    score/scoreview.h
    score/scoreview.cpp
    score/overlays.h
    score/overlays.cpp
    score/scoreeditor.h
    score/scoreeditor.cpp
    fretboard/fretboardview.h
    fretboard/fretboardview.cpp
    keyboard/keyboardstrip.h
    keyboard/keyboardstrip.cpp
    routine/slotbuilder.h
    routine/slotbuilder.cpp
    routine/routinesession.h
    routine/routinesession.cpp
    routine/routinetimer.h
    routine/routinetimer.cpp
    routine/routinerecorder.h
    routine/routinerecorder.cpp
    routine/instrumentpanel.h
    routine/instrumentpanel.cpp
    routine/modulehead.h
    routine/modulehead.cpp
    routine/todaypanel.h
    routine/todaypanel.cpp
    routine/chordballoon.h
    routine/chordballoon.cpp
    routine/notelabel.h
    routine/notelabel.cpp
    routine/optionnames.h
    routine/optionnames.cpp
    routine/adjustdialog.h
    routine/adjustdialog.cpp
    routine/settingsegment.h
    routine/settingsegment.cpp
    routine/routinescore.h
    routine/routinescore.cpp
    routine/inspectorpanel.h
    routine/inspectorpanel.cpp
    routine/routinehelp.h
    routine/routinehelp.cpp
    routine/helpwindow.h
    routine/helpwindow.cpp
    routine/statsmodel.h
    routine/statsmodel.cpp
    routine/statspanel.h
    routine/statspanel.cpp
    routine/statscalendar.h
    routine/statscalendar.cpp
    routine/statsfullview.h
    routine/statsfullview.cpp
    prefs/inlinemessage.h
    prefs/inlinemessage.cpp
    prefs/preferencesdialog.h
    prefs/preferencesdialog.cpp
    prefs/audiodevicepage.h
    prefs/audiodevicepage.cpp
    prefs/appearancepage.h
    prefs/appearancepage.cpp
    prefs/practicepage.h
    prefs/practicepage.cpp
    prefs/shortcutspage.h
    prefs/shortcutspage.cpp
    prefs/statspage.h
    prefs/statspage.cpp
    prefs/pathrow.h
    prefs/pathrow.cpp
    prefs/scoretabpage.h
    prefs/scoretabpage.cpp
    prefs/separationpage.h
    prefs/separationpage.cpp
    prefs/filespage.h
    prefs/filespage.cpp
    prefs/videopage.h
    prefs/videopage.cpp
)
qt_add_library(cc_ui STATIC ${CC_UI_SOURCES})
# icons.txt is read at configure time: without this a new icon name never reaches the resource file
# until something else reconfigures (the Release app shipped without circle-question-mark, 2026-11-27).
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS icons/icons.txt)
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/icons/icons.txt" CC_ICON_NAMES)
set(CC_ICON_FILES "")
foreach(name IN LISTS CC_ICON_NAMES)
    list(APPEND CC_ICON_FILES "icons/lucide/${name}.svg")
endforeach()
qt_add_resources(cc_ui "icons" PREFIX "/icons/lucide" BASE "icons/lucide" FILES ${CC_ICON_FILES})
# Fingerboard grain maps (user 2026-11-30 "실제 나무결로"): the luminance detail of CC0 wood photos (Poly Haven,
# third_party/polyhaven/README.md), 128 = flat; FretboardView colours them with the material tokens.
qt_add_resources(cc_ui "wood" PREFIX "/wood" BASE "wood" FILES wood/ebony.png wood/rosewood.png wood/maple.png)
target_include_directories(cc_ui PUBLIC ${CMAKE_SOURCE_DIR})
target_compile_definitions(cc_ui PUBLIC QT_NO_CAST_FROM_ASCII QT_NO_CAST_TO_ASCII)
target_link_libraries(cc_ui PUBLIC cc_core cc_generated Qt6::Widgets Qt6::Svg Qt6::Network Qt6::PrintSupport PRIVATE cc_verovio)
if(WIN32)
    target_link_libraries(cc_ui PRIVATE dwmapi) # Shell::applyTheme colours the window caption (Windows 11)
endif()
cc_lint_sources(${CC_UI_SOURCES})
