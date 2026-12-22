# application: GUI library (testable); the executable is defined in the top-level CMakeLists.txt
# the folders; headers are included by their name alone
set(CSR_APP_DIRS mainwindow load charts drawings database dialogs preferences style common)
add_library(csrui STATIC
    # main window, start-up, session
    mainwindow/mainwindow.h
    mainwindow/mainwindow.cpp
    mainwindow/mainwindow.ui
    mainwindow/singleinstance.h
    mainwindow/singleinstance.cpp
    mainwindow/session.h
    mainwindow/recentfiles.h
    mainwindow/disclaimer.h
    mainwindow/disclaimer.cpp
    mainwindow/about.h
    mainwindow/about.cpp
    # the tabs of an opened load
    load/loadview.h
    load/loadview.cpp
    load/propertypanel.h
    load/propertypanel.cpp
    load/chargeview.h
    load/chargeview.cpp
    load/laddercells.h
    load/measurementview.h
    load/measurementview.cpp
    load/photoview.h
    load/photoview.cpp
    load/reportview.h
    load/reportview.cpp
    # diagrams
    charts/curvechart.h
    charts/curvechart.cpp
    charts/measurementchart.h
    charts/measurementchart.cpp
    charts/vivacitychart.h
    charts/vivacitychart.cpp
    charts/chartcursor.h
    # cartridge and chamber drawings
    drawings/cartridgeview.h
    drawings/cartridgeview.cpp
    drawings/chamberview.h
    drawings/chamberview.cpp
    drawings/dimensionlabel.h
    drawings/drawingmath.h
    drawings/hovermeasure.h
    # lists and forms of the database records
    database/tablebrowser.h
    database/tablebrowser.cpp
    database/searchfilter.h
    database/selectrecorddialog.h
    database/selectrecorddialog.cpp
    database/recorddialog.h
    database/recorddialog.cpp
    database/recordviewdialog.h
    database/recordviewdialog.cpp
    database/recordfields.h
    database/recordfields.cpp
    database/qualitydelegate.h
    database/qualityrow.h
    database/qualityrow.cpp
    # the other dialogs
    dialogs/newloaddialog.h
    dialogs/newloaddialog.cpp
    dialogs/settingsdialog.h
    dialogs/settingsdialog.cpp
    dialogs/burnratedialog.h
    dialogs/burnratedialog.cpp
    dialogs/powdersearchdialog.h
    dialogs/powdersearchdialog.cpp
    dialogs/powderfitdialog.h
    dialogs/powderfitdialog.cpp
    dialogs/chronographimportdialog.h
    dialogs/chronographimportdialog.cpp
    dialogs/reporttemplatedialog.h
    dialogs/reporttemplatedialog.cpp
    dialogs/unitconverterdialog.h
    dialogs/unitconverterdialog.cpp
    # units, solver and language chosen by the user
    preferences/unitprefs.h
    preferences/unitprefs.cpp
    preferences/solverprefs.h
    preferences/solverprefs.cpp
    preferences/translation.h
    preferences/translation.cpp
    # look of the windows and widgets
    style/theme.h
    style/theme.cpp
    style/appfont.h
    style/appfont.cpp
    style/flags.h
    style/flags.cpp
    style/buttonstyle.h
    style/roundedcard.h
    style/titlebar.h
    style/titlebar.cpp
    style/windowborder.h
    style/dialogframe.h
    style/dialogframe.cpp
    # small helpers used by several views
    common/displayformat.h
    common/layoutstate.h
    common/savefile.h
    common/screenfit.h
)

target_include_directories(csrui PUBLIC ${CSR_APP_DIRS})
target_compile_definitions(csrui PUBLIC CSR_VERSION="${CSR_VERSION}")
target_link_libraries(csrui PUBLIC csrcore Qt6::Widgets Qt6::Charts Qt6::PrintSupport)
