# core library (no GUI): file formats, database access, ballistics solver
# the folders; headers are included by their name alone
set(CSR_CORE_DIRS ballistics load database report common)
add_library(csrcore STATIC
    # simulation, powder and primer models
    ballistics/solver.h
    ballistics/solver.cpp
    ballistics/simconfig.h
    ballistics/simconfig.cpp
    ballistics/obt.h
    ballistics/obt.cpp
    ballistics/barrel.h
    ballistics/burnfactors.h
    ballistics/burnfactors.cpp
    ballistics/physicalpowders.h
    ballistics/physicalpowders.cpp
    ballistics/primer.h
    ballistics/primer.cpp
    ballistics/shotparts.h
    ballistics/shotparts.cpp
    ballistics/powderfit.h
    ballistics/powderfit.cpp
    ballistics/powdersearch.h
    ballistics/powdersearch.cpp
    # load files, measurements and imports
    load/loadfile.h
    load/loadfile.cpp
    load/loadspec.h
    load/loadbuilder.h
    load/loadbuilder.cpp
    load/fieldnames.h
    load/fieldnames.cpp
    load/measurement.h
    load/measurement.cpp
    load/chronograph.h
    load/chronograph.cpp
    load/zipfile.h
    load/zipfile.cpp
    load/reference.h
    load/reference.cpp
    # records: database access and project data
    database/database.h
    database/database.cpp
    database/dbfields.h
    database/dbfields.cpp
    database/projectdata.h
    database/projectdata.cpp
    # report templates
    report/report.h
    report/report.cpp
    report/reportformat.h
    report/reportformat.cpp
    report/wiki.h
    report/wiki.cpp
    # units, numbers, dates, language, log
    common/units.h
    common/units.cpp
    common/numeric.h
    common/dates.h
    common/dates.cpp
    common/language.h
    common/language.cpp
    common/log.h
    common/log.cpp
    common/lazyfile.h
)

target_include_directories(csrcore PUBLIC ${CSR_CORE_DIRS})
target_link_libraries(csrcore PUBLIC Qt6::Core Qt6::Xml Qt6::Sql)
target_compile_options(csrcore PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic>)
