set(SYSTEM_INCLUDE_DIRECTORIES
${SYSTEM_INCLUDE_DIRECTORIES}
${BASE_INCLUDE_DIRECTORIES}
${ucesb_INCLUDE_DIR}
)

set(INCLUDE_DIRECTORIES
#put here all directories where header files are located
${C4ROOT_SOURCE_DIR}/c4base
${C4ROOT_SOURCE_DIR}/c4source
${C4ROOT_SOURCE_DIR}/c4source/base
${C4ROOT_SOURCE_DIR}/c4source/wr
${C4ROOT_SOURCE_DIR}/c4source/frs
${C4ROOT_SOURCE_DIR}/c4source/lisa
${C4ROOT_SOURCE_DIR}/atima
${C4ROOT_SOURCE_DIR}/c4source/aida
${C4ROOT_SOURCE_DIR}/c4source/bplast
${C4ROOT_SOURCE_DIR}/c4source/fatima
${C4ROOT_SOURCE_DIR}/c4source/germanium
${C4ROOT_SOURCE_DIR}/c4source/degas
${C4ROOT_SOURCE_DIR}/c4source/bgo
${C4ROOT_SOURCE_DIR}/c4source/beammonitor
${C4ROOT_SOURCE_DIR}/c4source/bb7
${C4ROOT_SOURCE_DIR}/c4source/fimp
${C4ROOT_SOURCE_DIR}/c4source/mcp
${C4ROOT_SOURCE_DIR}/c4source/stefan
${C4ROOT_SOURCE_DIR}/c4source/digitisers/tamex
${C4ROOT_SOURCE_DIR}/c4source/digitisers/febex
${C4ROOT_SOURCE_DIR}/c4source/digitisers/vme
${C4ROOT_SOURCE_DIR}/c4source/digitisers/clocktdc
${C4ROOT_SOURCE_DIR}/c4data
${C4ROOT_SOURCE_DIR}/c4data/frsData
${C4ROOT_SOURCE_DIR}/c4data/lisaData
${C4ROOT_SOURCE_DIR}/c4data/bgoData
${C4ROOT_SOURCE_DIR}/c4data/wrData
${C4ROOT_SOURCE_DIR}/c4data/aidaData
${C4ROOT_SOURCE_DIR}/c4data/bplastData
${C4ROOT_SOURCE_DIR}/c4data/fatimaData
${C4ROOT_SOURCE_DIR}/c4data/germaniumData
${C4ROOT_SOURCE_DIR}/c4data/beammonitorData
${C4ROOT_SOURCE_DIR}/c4data/timemachineData
${C4ROOT_SOURCE_DIR}/c4data/bb7Data
${C4ROOT_SOURCE_DIR}/c4data/fimpData
${C4ROOT_SOURCE_DIR}/c4data/mcpData
${C4ROOT_SOURCE_DIR}/c4data/stefanData
${C4ROOT_SOURCE_DIR}/c4data/digitisers/tamexData
${C4ROOT_SOURCE_DIR}/c4data/digitisers/febexData
${C4ROOT_SOURCE_DIR}/c4data/digitisers/vmeData
${C4ROOT_SOURCE_DIR}/c4data/degasData
${C4ROOT_SOURCE_DIR}/c4data/baseData
)

set(LINK_DIRECTORIES
${ROOT_LIBRARY_DIR}
${FAIRROOT_LIBRARY_DIR}
${ucesb_LIBRARY_DIR}
)

include_directories( ${INCLUDE_DIRECTORIES})
include_directories(SYSTEM ${SYSTEM_INCLUDE_DIRECTORIES})
link_directories( ${LINK_DIRECTORIES})

set(SRCS
./base/UcesbSource.cxx
./base/UnpackReader.cxx
./base/ErrorCountReader.cxx
./base/c4Reader.cxx
./base/CorrelationsMap.cxx
./digitisers/tamex/TamexFineTimeCalibration.cxx
./degas/DegasReader.cxx
./degas/DegasRaw2Cal.cxx
./degas/DegasCal2Anl.cxx
./aida/AidaReader.cxx
./aida/AidaCal2Hit.cxx
./aida/AidaUnpack2Cal.cxx
./frs/FrsReader.cxx
./frs/FrsRaw2Cal.cxx
./frs/FrsCal2Hit.cxx
./germanium/GermaniumReader.cxx
./germanium/GermaniumTraceReader.cxx
./lisa/LisaReader.cxx
./lisa/LisaFastRaw2Cal.cxx
./lisa/LisaAna2Cal.cxx
./lisa/LisaCal2Hit.cxx
./lisa/LisaHit2Histo.cxx
../atima/Atima.cxx
./lisa/LisaRaw2Ana.cxx
./bplast/bPlastReader.cxx
./bplast/bPlastRaw2Cal.cxx
./beammonitor/BeamMonitorReader.cxx
./germanium/GermaniumRaw2Cal.cxx
./germanium/GermaniumCal2Anl.cxx
./fatima/FatimaReader.cxx
./fatima/FatimaRaw2Cal.cxx
./bgo/BGOReader.cxx
./bgo/BGORaw2Cal.cxx
./fatima/FatimaVmeReader.cxx
./fatima/FatimaVmeRaw2Cal.cxx
./fatima/FatimaVmeCalibrator.cxx
./bb7/BB7Reader.cxx
./bb7/BB7Raw2Cal.cxx
./bb7/BB7FebexRaw2Cal.cxx
./bb7/BB7FebexCal2Hit.cxx
./fimp/FimpReader.cxx
./fimp/FimpRaw2Cal.cxx
./mcp/H10MCPReader.cxx
./mcp/H10MCPRaw2Cal.cxx
./mcp/H10MCPCal2Ana.cxx
./stefan/StefanReader.cxx
./stefan/StefanRaw2Cal.cxx
./stefan/StefanCal2Hit.cxx

./test/TestReader.cxx
)

Set(STRUCT_HEADERS
./degas/ext_h101_degas.h
./degas/ext_h101_degas_traces.h
./base/ext_h101_unpack.h
./aida/ext_h101_aida.h
./frs/ext_h101_frs.h
./lisa/ext_h101_lisa.h
./germanium/ext_h101_germanium.h
./germanium/ext_h101_germanium_traces.h
./bplast/ext_h101_bplast.h
./beammonitor/ext_h101_beammonitor.h
./fatima/ext_h101_fatima.h
./fatima/ext_h101_fatimavme.h
./bgo/ext_h101_bgo.h
./bb7/ext_h101_bb7vme.h
./bb7/ext_h101_bbfebex.h
./fimp/ext_h101_fimp.h
./mcp/ext_h101_mcp.h
./stefan/ext_h101_stefan.h

./test/ext_h101_test.h
)

select_sources(SRCS)
select_sources(STRUCT_HEADERS)
select_first_header(STRUCT_HEADERS)

# fill list of header files from list of source files
# by exchanging the file extension
CHANGE_FILE_EXTENSION(*.cxx *.h HEADERS "${SRCS}")
Set(HEADERS ${STRUCT_HEADERS} ${HEADERS})

set(LINKDEF SourceLinkDef.h)
set(DEPENDENCIES
    GeoBase ParBase Base FairTools Online
    c4Base c4Data Core Geom GenVector
    Physics Matrix MathCore
    ${ucesb_LIBRARY_SHARED})
#MbsAPI
set(LIBRARY_NAME c4source)

if(WITH_ATIMA)
    list(APPEND DEPENDENCIES ${CATIMA_LIBRARY})
endif()

GENERATE_LIBRARY()

if(WITH_ATIMA)
    set_source_files_properties(../atima/Atima.cxx PROPERTIES
        COMPILE_DEFINITIONS WITH_ATIMA
        INCLUDE_DIRECTORIES ${CATIMA_INCLUDE_DIR})
endif()

add_executable(fimp_calibration_test EXCLUDE_FROM_ALL
    ../tests/integration/fimp_calibration_test.cxx)
target_link_libraries(fimp_calibration_test PRIVATE
    c4source c4Data c4Base Base Online Core FairLogger::FairLogger ${ucesb_LIBRARY_SHARED})

add_executable(frs_ion_identification_test EXCLUDE_FROM_ALL
    ../tests/integration/frs_ion_identification_test.cxx)
target_link_libraries(frs_ion_identification_test PRIVATE
    c4source c4Data c4Base Base Online Core Hist MathCore RIO pthread FairLogger::FairLogger ${ucesb_LIBRARY_SHARED})

add_executable(frs_empty_events_test EXCLUDE_FROM_ALL
    ../tests/integration/frs_empty_events_test.cxx)
target_link_libraries(frs_empty_events_test PRIVATE
    c4source c4Data c4Base Base Online Core MathCore pthread FairLogger::FairLogger ${ucesb_LIBRARY_SHARED})

add_executable(experiment_file_test EXCLUDE_FROM_ALL
    ../tests/integration/experiment_file_test.cxx)
target_link_libraries(experiment_file_test PRIVATE
    c4source c4Data c4Base Base Online Core FairLogger::FairLogger ${ucesb_LIBRARY_SHARED})

add_executable(mcp_tamex_test EXCLUDE_FROM_ALL
    ../tests/integration/mcp_tamex_test.cxx)
target_link_libraries(mcp_tamex_test PRIVATE
    c4source c4Data c4Base Base Online Core FairLogger::FairLogger ${ucesb_LIBRARY_SHARED})

if("aida" IN_LIST SELECTED_DETECTORS)
    add_executable(aida_implant_veto_test EXCLUDE_FROM_ALL
        ../tests/integration/aida_implant_veto_test.cxx)
    target_link_libraries(aida_implant_veto_test PRIVATE
        c4source c4Data c4Base Base Online Core FairLogger::FairLogger ${ucesb_LIBRARY_SHARED})
endif()

if(TARGET c4source AND "lisa" IN_LIST SELECTED_DETECTORS AND "frs" IN_LIST SELECTED_DETECTORS)
    add_executable(lisa_reactions_test EXCLUDE_FROM_ALL
        ../tests/integration/lisa_reactions_test.cxx)
    target_include_directories(lisa_reactions_test PRIVATE ./lisa ../atima)
    target_link_libraries(lisa_reactions_test PRIVATE
        c4source c4Data c4Base Base Online Core FairLogger::FairLogger ${ucesb_LIBRARY_SHARED})
endif()
