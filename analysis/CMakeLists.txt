Set(SYSTEM_INCLUDE_DIRECTORIES
${SYSTEM_INCLUDE_DIRECTORIES}
${BASE_INCLUDE_DIRECTORIES}
)

set(INCLUDE_DIRECTORIES
#put here all directories where header files are located
${C4ROOT_SOURCE_DIR}/c4base
${C4ROOT_SOURCE_DIR}/c4data
${C4ROOT_SOURCE_DIR}/c4data/frsData
${C4ROOT_SOURCE_DIR}/c4data/germaniumData
${C4ROOT_SOURCE_DIR}/c4data/degasData
${C4ROOT_SOURCE_DIR}/c4data/aidaData
${C4ROOT_SOURCE_DIR}/c4data/bplastData
${C4ROOT_SOURCE_DIR}/c4data/fatimaData
${C4ROOT_SOURCE_DIR}/c4data/bgoData
${C4ROOT_SOURCE_DIR}/c4data/lisaData
${C4ROOT_SOURCE_DIR}/c4data/wrData
${C4ROOT_SOURCE_DIR}/c4data/beammonitorData
${C4ROOT_SOURCE_DIR}/c4data/timemachineData
${C4ROOT_SOURCE_DIR}/c4data/baseData
${C4ROOT_SOURCE_DIR}/c4data/bb7Data
${C4ROOT_SOURCE_DIR}/c4data/digitisers/febexData
${C4ROOT_SOURCE_DIR}/c4data/digitisers/vmeData
${C4ROOT_SOURCE_DIR}/c4data/fimpData
${C4ROOT_SOURCE_DIR}/c4data/mcpData
${C4ROOT_SOURCE_DIR}/c4data/stefanData
${C4ROOT_SOURCE_DIR}/analysis
${C4ROOT_SOURCE_DIR}/analysis/frs
${C4ROOT_SOURCE_DIR}/analysis/pars
${C4ROOT_SOURCE_DIR}/analysis/offline
${C4ROOT_SOURCE_DIR}/analysis/nearline
${C4ROOT_SOURCE_DIR}/analysis/nearline/bplast
${C4ROOT_SOURCE_DIR}/analysis/online
${C4ROOT_SOURCE_DIR}/analysis/online/frs
${C4ROOT_SOURCE_DIR}/analysis/correlations
${C4ROOT_SOURCE_DIR}/analysis/nearline/degas
${C4ROOT_SOURCE_DIR}/analysis/nearline/fatima
${C4ROOT_SOURCE_DIR}/analysis/online/degas
${C4ROOT_SOURCE_DIR}/analysis/online/fatima
${C4ROOT_SOURCE_DIR}/analysis/online/bplast
${C4ROOT_SOURCE_DIR}/c4source
${C4ROOT_SOURCE_DIR}/c4source/frs
${C4ROOT_SOURCE_DIR}/c4source/base
${C4ROOT_SOURCE_DIR}/c4source/degas
${C4ROOT_SOURCE_DIR}/c4source/digitisers/febex
${C4ROOT_SOURCE_DIR}/c4source/bplast
${C4ROOT_SOURCE_DIR}/c4source/bb7
${C4ROOT_SOURCE_DIR}/c4source/fimp
${C4ROOT_SOURCE_DIR}/c4source/mcp
${C4ROOT_SOURCE_DIR}/c4source/stefan
)

include_directories( ${INCLUDE_DIRECTORIES})
include_directories(SYSTEM ${SYSTEM_INCLUDE_DIRECTORIES})

link_directories(${FAIRROOT_LIBRARY_DIR} ${ROOT_LIBRARY_DIR})

set(SRCS
#online
./online/germanium/GermaniumOnlineSpectra.cxx
./online/degas/DegasOnlineSpectra.cxx
./online/germanium/GermaniumLabTest.cxx
./online/degas/DegasLabTest.cxx
./nearline/germanium/GermaniumResolution.cxx
./nearline/degas/DegasResolution.cxx
./online/beammonitor/BeamMonitorOnlineSpectra.cxx
./online/errors/ErrorCountSpectra.cxx
./online/lisa/LisaOnlineSpectra.cxx
./online/lisa/LisaFastOnlineSpectra.cxx
./online/lisa/LisaOnlineSpectraDaq.cxx
./online/aida/AidaOnlineSpectra.cxx
./online/aida/AidaPulserWalkthrough.cxx
./online/bplast/bPlastOnlineSpectra.cxx
./online/fatima/FatimaOnlineSpectra.cxx
./online/fatima/FatimaVmeOnlineSpectra.cxx
./online/frs/FrsOnlineSpectra.cxx
./online/frs/FrsRawSpectra.cxx
./online/frs/FrsCalSpectra.cxx
./online/bgo/BGOOnlineSpectra.cxx
./online/degas/DegasBGOOnlineSpectra.cxx
./online/bb7/BB7OnlineSpectra.cxx
./online/bb7/BB7FebexOnlineSpectra.cxx
./online/fimp/FimpOnlineSpectra.cxx
./online/mcp/H10MCPOnlineSpectra.cxx
./online/stefan/StefanOnlineSpectra.cxx

# nearline/offline
./nearline/bplast/bPlastNearlineSpectra.cxx
./nearline/fatima/FatimaNearlineSpectra.cxx
./nearline/fatima/FatimaVmeNearlineSpectra.cxx
./nearline/aida/AidaNearlineSpectra.cxx
./nearline/frs/FrsNearlineSpectra.cxx
./nearline/frs/FrsRawNearlineSpectra.cxx
./nearline/germanium/GermaniumNearlineSpectra.cxx
./nearline/degas/DegasNearlineSpectra.cxx
./nearline/bgo/BGONearlineSpectra.cxx
./nearline/degas/DegasBGONearlineSpectra.cxx
./nearline/lisa/LisaNearlineSpectra.cxx
./nearline/lisa/LisaFastNearlineSpectra.cxx
./nearline/lisa/LisaNearlineSpectraDaq.cxx
./nearline/lisa/LisaNearlineSpectraAna.cxx
./nearline/lisa/LisaTraceAnalysis.cxx
./nearline/lisa/LisaTraceCorrelation.cxx
./nearline/fimp/FimpNearlineSpectra.cxx
./nearline/bb7/BB7NearlineSpectra.cxx
./nearline/lisa/LisaNearlineSpectra.cxx
./nearline/mcp/H10MCPNearlineSpectra.cxx
./nearline/stefan/StefanNearlineSpectra.cxx

## correlations ##
./correlations/online/TimeMachineOnline.cxx
./correlations/WhiterabbitCorrelation.cxx
./correlations/online/WhiterabbitCorrelationOnline.cxx
./correlations/nearline/WhiterabbitCorrelationNearline.cxx
./correlations/nearline/TimeMachineNearline.cxx
./correlations/IonCorrelations.cxx
./correlations/IonTable.cxx
./correlations/LiveIonTable.cxx
./correlations/online/IonCorrelationsOnline.cxx
./correlations/nearline/IonCorrelationsNearline.cxx
./correlations/FrsAidaCorrelations.cxx
./correlations/online/FrsAidaCorrelationsOnline.cxx
./correlations/FrsFatimaCorrelations.cxx
./correlations/FrsGermaniumCorrelations.cxx
./correlations/FrsDegasCorrelations.cxx
./correlations/nearline/FrsFatimaCorrelationsNearline.cxx
./correlations/nearline/FrsGermaniumCorrelationsNearline.cxx
./correlations/nearline/FrsDegasCorrelationsNearline.cxx
./correlations/AidaFatimaCorrelations.cxx
./nearline/fatima/FatimaTimingAnalysis.cxx
./nearline/fatima/FatimaTimingAnalysisSummed.cxx
./correlations/nearline/FatimaTimingAnalysisSummedGeGated.cxx
./correlations/nearline/FatimaTimingAnalysisSummedDegasGated.cxx
./nearline/fatima/FatimaSinglesAnalysis.cxx
./correlations/AidaGermaniumCorrelations.cxx
./correlations/AidaDegasCorrelations.cxx
./correlations/bPlastGermaniumCorrelations.cxx
./correlations/bPlastDegasCorrelations.cxx
./correlations/online/bPlastGermaniumCorrelationsOnline.cxx
./correlations/online/bPlastDegasCorrelationsOnline.cxx
./correlations/online/BB7GermaniumCorrelationsOnline.cxx
./correlations/online/BB7DegasCorrelationsOnline.cxx
./correlations/triplePlusCorrs/BetaIonCorrelations.cxx


./correlations/online/LisaFrsCorrelationsOnline.cxx
./correlations/LisaFrsCorrelations.cxx

)


#file(GLOB SRCS ./online/*.cxx ./offline/*.cxx ./pars/*.cxx)

select_sources(SRCS)

# fill list of header files from list of source files
# by exchanging the file extension
CHANGE_FILE_EXTENSION(*.cxx *.h HEADERS "${SRCS}")

Set(LINKDEF AnaLinkDef.h)

# Set(DEPENDENCIES
# GeoBase ParBase MbsAPI Base FairTools c4Base c4Data Core Geom GenVector Physics Matrix MathCore

# )

Set(DEPENDENCIES
GeoBase ParBase Base FairTools Online c4Base c4Data Core Geom GenVector Physics Matrix MathCore

)

Set(LIBRARY_NAME c4Analysis)

GENERATE_LIBRARY()

add_executable(ion_correlations_test EXCLUDE_FROM_ALL
    ../tests/integration/ion_correlations_test.cxx)
target_include_directories(ion_correlations_test PRIVATE ./correlations ./correlations/nearline ./correlations/online)
target_link_libraries(ion_correlations_test PRIVATE
    c4Analysis c4Data c4Base Base Online Core Hist RIO Tree FairLogger::FairLogger)

add_executable(whiterabbit_correlation_test EXCLUDE_FROM_ALL
    ../tests/integration/whiterabbit_correlation_test.cxx)
target_include_directories(whiterabbit_correlation_test PRIVATE ./correlations ./correlations/nearline)
target_link_libraries(whiterabbit_correlation_test PRIVATE
    c4Analysis c4Data c4Base Base Online Core Hist RIO Tree FairLogger::FairLogger)

if("degas" IN_LIST SELECTED_DETECTORS AND "fatima" IN_LIST SELECTED_DETECTORS AND "frs" IN_LIST SELECTED_DETECTORS)
    add_executable(gamma_time_cuts_test EXCLUDE_FROM_ALL
        ../tests/integration/gamma_time_cuts_test.cxx)
    target_include_directories(gamma_time_cuts_test PRIVATE
        ./correlations ./correlations/nearline ./online/degas ./online/fatima ./nearline/degas ./nearline/fatima)
    target_link_libraries(gamma_time_cuts_test PRIVATE
        c4Analysis c4Data c4Base Base Online Core Gpad Graf Hist RHTTP RIO Tree FairLogger::FairLogger)
endif()

if(WITH_UCESB)
    add_executable(despec_hits_test EXCLUDE_FROM_ALL
        ../tests/integration/despec_hits_test.cxx)
    target_include_directories(despec_hits_test PRIVATE ./nearline/degas ../c4source/fatima ../c4source/bplast)
    target_link_directories(despec_hits_test PRIVATE ${ucesb_LIBRARY_DIR})
    target_link_libraries(despec_hits_test PRIVATE
        c4Analysis c4source c4Data c4Base Base Online Core Hist RIO Tree FairLogger::FairLogger ${ucesb_LIBRARY_SHARED})

    add_executable(lisa_reader_test EXCLUDE_FROM_ALL
        ../tests/integration/lisa_reader_test.cxx)
    target_include_directories(lisa_reader_test PRIVATE ./correlations ./correlations/online ../c4source/lisa ../c4data/digitisers/tamexData ${ucesb_INCLUDE_DIR})
    target_link_directories(lisa_reader_test PRIVATE ${ucesb_LIBRARY_DIR})
    target_link_libraries(lisa_reader_test PRIVATE
        c4Analysis c4source c4Data c4Base Base Online Core FairLogger::FairLogger ${ucesb_LIBRARY_SHARED})
endif()

if("frs" IN_LIST SELECTED_DETECTORS)
    add_executable(frs_spectra_test EXCLUDE_FROM_ALL
        ../tests/integration/frs_spectra_test.cxx)
    target_include_directories(frs_spectra_test PRIVATE ./nearline/frs)
    target_link_libraries(frs_spectra_test PRIVATE
        c4Analysis c4Data c4Base Base Online Core Hist RIO Tree FairLogger::FairLogger)
endif()

if("lisa" IN_LIST SELECTED_DETECTORS)
    add_executable(lisa_fast_spectra_test EXCLUDE_FROM_ALL
        ../tests/integration/lisa_fast_spectra_test.cxx)
    target_include_directories(lisa_fast_spectra_test PRIVATE ./nearline/lisa ./online/lisa)
    target_link_libraries(lisa_fast_spectra_test PRIVATE
        c4Analysis c4Data c4Base Base Online Core Hist RIO Tree RHTTP FairLogger::FairLogger)
endif()

if("lisa" IN_LIST SELECTED_DETECTORS AND "frs" IN_LIST SELECTED_DETECTORS)
    add_executable(lisa_spectra_test EXCLUDE_FROM_ALL
        ../tests/integration/lisa_spectra_test.cxx)
    target_include_directories(lisa_spectra_test PRIVATE ./nearline/lisa ./correlations)
    target_link_libraries(lisa_spectra_test PRIVATE
        c4Analysis c4Data c4Base Base Online Core Hist RIO Tree FairLogger::FairLogger)
endif()
