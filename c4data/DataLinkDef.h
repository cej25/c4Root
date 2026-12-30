// clang-format off

#ifdef __CINT__

#pragma link off all globals;
#pragma link off all classes;
#pragma link off all functions;

// Aida
#pragma link C++ class AidaUnpackAdcItem+;
#pragma link C++ class AidaUnpackFlowItem+;
#pragma link C++ class AidaUnpackScalerItem+;
#pragma link C++ class std::vector<AidaUnpackAdcItem>+;
#pragma link C++ class std::vector<AidaUnpackFlowItem>+;
#pragma link C++ class std::vector<AidaUnpackScalerItem>+;
#pragma link C++ class AidaCalAdcItem+;
#pragma link C++ class std::vector<AidaCalAdcItem>+;
#pragma link C++ class AidaHit+;
#pragma link C++ class std::vector<AidaHit>+;

// BB7
#pragma link C++ class BB7FebexRawBoard+;
#pragma link C++ class std::vector<BB7FebexRawBoard>+;
#pragma link C++ class BB7FebexRawCrate+;
#pragma link C++ class BB7FebexRawData+;
#pragma link C++ class BB7V7x5RawHit+;
#pragma link C++ class std::vector<BB7V7x5RawHit>+;
#pragma link C++ class BB7VmeRawData+;
#pragma link C++ class BB7FebexCalItem+;
#pragma link C++ class BB7FebexHitItem+;

#pragma link C++ class BB7VmeImplantItem+;
#pragma link C++ class BB7VmeDecayItem+;
#pragma link C++ class BB7VmeResidualItem+;

// BeamMonitor
#pragma link C++ class BeamMonitorItem+;
#pragma link C++ class BeamMonitorRawData+;

// BGO
#pragma link C++ class BGOTwinpeaksData+;
#pragma link C++ class BGOTwinpeaksCalData+;

// bPlast
#pragma link C++ class bPlastTwinpeaksData+;
#pragma link C++ class bPlastTwinpeaksCalData+;

// Fatima
#pragma link C++ class FatimaTwinpeaksData+;
#pragma link C++ class FatimaTwinpeaksCalData+;

#pragma link C++ class V1751RawData+;
#pragma link C++ class V1290RawData+;
#pragma link C++ class FatimaVmeQdcCalHit+;
#pragma link C++ class FatimaVmeTdcCalHit+;
#pragma link C++ class FatimaVmeQDCItem+;
#pragma link C++ class FatimaVmeTDCItem+;
#pragma link C++ class std::vector<FatimaVmeQDCItem>+;
#pragma link C++ class std::vector<FatimaVmeTDCItem>+;
#pragma link C++ class FatimaVmeQDCCalItem+;
#pragma link C++ class FatimaVmeTDCCalItem+;
#pragma link C++ class FatimaVmeResiduals+;

// FIMP
#pragma link C++ class FimpItem+;
#pragma link C++ class FimpCalItem+;

// FRS
#pragma link C++ class FrsTpatItem+;
#pragma link C++ class FrsScalerItem+;
#pragma link C++ class FrsSciItem+;
#pragma link C++ class FrsMusicItem+;
#pragma link C++ class FrsTpcItem+;
#pragma link C++ class FrsCalSciItem+;
#pragma link C++ class FrsCalMusicItem+;
#pragma link C++ class FrsCalTpcItem+;
#pragma link C++ class FrsHitItem+;
#pragma link C++ class FrsMultiHitItem+;

// FRS parameter classes
#pragma link C++ class TFRSParameter+;
#pragma link C++ class TMWParameter+;
#pragma link C++ class TTPCParameter+;
#pragma link C++ class TMUSICParameter+;
#pragma link C++ class TSCIParameter+;
#pragma link C++ class TIDParameter+;
#pragma link C++ class TSIParameter+;
#pragma link C++ class TRangeParameter+;
#pragma link C++ class TLABRParameter+;
#pragma link C++ class TMRTOFMSParameter+;
#pragma link C++ class FrsGate+;

// Germanium
#pragma link C++ class GermaniumFebexData+;
#pragma link C++ class GermaniumCalData+;
#pragma read sourceClass="GermaniumCalData" version="[1-2]" targetClass="GermaniumCalData" \
    source="uint32_t fdetector_id" target="ftrace" code="{ ftrace.clear(); }"
#pragma link C++ class GermaniumFebexTraceData+;

// Shared TAMEX electronics Raw data
#pragma link C++ class TamexRawWord+;
#pragma link C++ class std::vector<TamexRawWord>+;
#pragma link C++ class TamexRawData+;
#pragma link C++ class std::vector<TamexRawData>+;
#pragma link C++ class std::vector<V1751RawData>+;
#pragma link C++ class std::vector<V1290RawData>+;
#pragma link C++ class FatimaTamexRaw+;
#pragma link C++ class FatimaVmeChainRaw+;
// Version 1 used one-based UCESB indices for FATIMA. BB7 already stored hardware channels.
// The existing wrId leaf triggers the rule for split ROOT trees.
#pragma read sourceClass="FatimaVmeChainRaw" version="[1]" targetClass="FatimaVmeChainRaw" \
    source="std::uint16_t wrId" target="tdcChannelBase" code="{ tdcChannelBase = 1; }"
#pragma link C++ class FatimaRawData+;
#pragma link C++ class FebexRawHit+;
#pragma read sourceClass="FebexRawHit" version="[1]" targetClass="FebexRawHit" \
    source="" target="hasConvertedValues" code="{ hasConvertedValues = false; }"
#pragma read sourceClass="FebexRawHit" version="[1-2]" targetClass="FebexRawHit" \
    source="std::uint32_t energyWord" target="trace" code="{ trace.clear(); }"
#pragma link C++ class std::vector<FebexRawHit>+;
#pragma link C++ class FebexRawData+;
#pragma link C++ class std::vector<FebexRawData>+;
#pragma link C++ class DegasRawData+;
#pragma link C++ class TDegasConfiguration+;
#pragma link C++ class DegasCalData+;

// HISPEC10 MCP
#pragma link C++ class H10MCPTwinpeaksData+;
#pragma link C++ class H10MCPTwinpeaksCalData+;
#pragma link C++ class H10MCPTwinpeaksAnaData+;

// LISA
#pragma link C++ class LisaItem+;
#pragma link C++ class LisaCalItem+;
#pragma link C++ class LisaAnaItem+;
#pragma link C++ class LisaHitItem+;
#pragma link C++ class LisaHistoItem+;
#pragma link C++ class std::vector<LisaHistoItem>+;
#pragma link C++ class LisaTraceData+;
#pragma link C++ class LisaGate+;
#pragma link C++ class LisaFastCalData+;

// STEFAN
#pragma link C++ class StefanFebexItem+;
#pragma link C++ class StefanCalItem+;
#pragma link C++ class StefanHitItem+;

// TimeMachine
#pragma link C++ class TimeMachineData+;

// Configuration Classes
#pragma link C++ class TFrsConfiguration+;
#pragma link C++ class TAidaConfiguration+;
#pragma link C++ class TGermaniumConfiguration+;
#pragma link C++ class TFatimaTwinpeaksConfiguration+;
#pragma link C++ class TFatimaVmeConfiguration+;
#pragma link C++ class TBGOTwinpeaksConfiguration+;
#pragma link C++ class TbPlastConfiguration+;
#pragma link C++ class TCorrelationsConfiguration+;
#pragma link C++ class TExperimentConfiguration+;
#pragma link C++ class TBB7VmeConfiguration+;
#pragma link C++ class TBB7FebexConfiguration+;
#pragma link C++ class TLisaConfiguration+;
#pragma link C++ class TLisaFastConfiguration+;
#pragma link C++ class TFimpConfiguration+;
#pragma link C++ class TH10MCPConfiguration+;
#pragma link C++ class TStefanConfiguration+;


#endif
