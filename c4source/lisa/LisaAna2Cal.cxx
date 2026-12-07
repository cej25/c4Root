/******************************************************************************
 *   Copyright (C) 2024 GSI Helmholtzzentrum für Schwerionenforschung GmbH    *
 *   Copyright (C) 2024 Members of HISPEC/DESPEC Collaboration                *
 *                                                                            *
 *             This software is distributed under the terms of the            *
 *                 GNU General Public Licence (GPL) version 3,                *
 *                    copied verbatim in the file "LICENSE".                  *
 *                                                                            *
 * In applying this license GSI does not waive the privileges and immunities  *
 * granted to it by virtue of its status as an Intergovernmental Organization *
 * or submit itself to any jurisdiction.                                      *
 ******************************************************************************
 *                       E.M. Gandolfo, C.E. Jones                            *
 *                               25.11.24                                     *
 ******************************************************************************/

//WIP
// FairRoot
#include "FairTask.h"
#include "FairLogger.h"
#include "FairRootManager.h"
#include "FairRunAna.h"
#include "FairRunOnline.h"
#include "FairRuntimeDb.h"
#include "TString.h"

// c4
#include "LisaAna2Cal.h"
#include "c4Logger.h"

// ROOT

#include <vector>
#include <numeric> 
#include "TVector.h"
#include "TVector3.h"
#include "TMath.h"

LisaAna2Cal::LisaAna2Cal()
    :   FairTask()
    ,   header(nullptr)
    ,   fNEvents(0)
    ,   fOnline(kFALSE)
    ,   lisaArray(nullptr)
    ,   lisaAnaArray(nullptr)
    ,   lisaCalArray(new std::vector<LisaCalItem>)
{
    lisa_config = TLisaConfiguration::GetInstance();
    detector_mapping = lisa_config->Mapping();   
}



LisaAna2Cal::~LisaAna2Cal()
{
    delete lisaArray;
    delete lisaAnaArray;
    delete lisaCalArray;
}

InitStatus LisaAna2Cal::Init()
{
    FairRootManager* mgr = FairRootManager::Instance();
    c4LOG_IF(fatal, NULL == mgr, "FairRootManager not found");

    header = (EventHeader*)mgr->GetObject("EventHeader.");
    c4LOG_IF(error, !header, "Branch EventHeader. not found");

    lisaArray = mgr->InitObjectAs<decltype(lisaArray)>("LisaData");
    c4LOG_IF(fatal, !lisaArray, "Branch LisaData not found!");

    lisaAnaArray = mgr->InitObjectAs<decltype(lisaAnaArray)>("LisaAnaData");
    c4LOG_IF(fatal, !lisaAnaArray, "Branch LisaAnaData not found!");
    
    mgr->RegisterAny("LisaCalData", lisaCalArray, !fOnline);

    return kSUCCESS;
}


//:::
void LisaAna2Cal::PrintDetectorGainM()
{
    if (lisa_config->GainMatchingLoaded())
    {
        for (const auto& entry : lisa_config->GainMatchingCoefficients())
        {
            std::cout << "Detector (#layer,#x,#y): " << entry.first.first << " " << entry.first.second.first << " " << entry.first.second.second << "\n";
            std::cout << " slope : " << entry.second.first << " intercept : " << entry.second.second << "\n";
        }
    }
    else
    {
        c4LOG(info, "Gain matching parameters are not loaded");
    }
}   

void LisaAna2Cal::PrintDetectorGainM_MWD()
{
    if (lisa_config->GainMatchingMWDLoaded())
    {
        for (const auto& entry : lisa_config->GainMatchingMWDCoefficients())
        {
            std::cout << "Detector (#layer,#x,#y): " << entry.first.first << " " << entry.first.second.first << " " << entry.first.second.second << "\n";
            std::cout << " slope MWD : " << entry.second.first << " intercept MWD : " << entry.second.second << "\n";
        }
    }
    else
    {
        c4LOG(info, "Gain matching MWD parameters are not loaded");
    }
}  

void LisaAna2Cal::PrintDetectorGainM_dEdX()
{
    if (lisa_config->GainMatchingdEdXLoaded())
    {
        for (const auto& entry : lisa_config->GainMatchingdEdXCoefficients())
        {
            std::cout << "Detector (#layer,#x,#y): " << entry.first.first << " " << entry.first.second.first << " " << entry.first.second.second << "\n";
            std::cout << " slope dEdX : " << entry.second.first << " intercept dEdX : " << entry.second.second << "\n";
        }
    }
    else
    {
        c4LOG(info, "Gain matching dEdX parameters are not loaded");
    }
} 
//:::


void LisaAna2Cal::Exec(Option_t* option)
{
    lisaCalArray->clear();

    for (auto const & lisaAnaItem : *lisaAnaArray)
    {          
        std::pair<int, int> unmapped_channel = {lisaAnaItem.Get_board_id(), lisaAnaItem.Get_channel_id_traces()};
        //Get_channel_id_traces() when taking the id information from the trace header
        //Get_channel_id() when taking the id information from the header

        if (lisa_config->MappingLoaded())
        {
            if (detector_mapping.count(unmapped_channel) > 0)
            {
                
                //c4LOG(info,"br time from ana2cal: " << lisaAnaItem.Get_br_t());
                
                int layer_id = detector_mapping.at(unmapped_channel).first.first;                        
                int xpos     = detector_mapping.at(unmapped_channel).first.second.first;                 
                int ypos     = detector_mapping.at(unmapped_channel).first.second.second;                
                std::string city = detector_mapping.at(unmapped_channel).second.second.first;        
                std::string det_sn   = detector_mapping.at(unmapped_channel).second.second.second;       
                float thickness      = detector_mapping.at(unmapped_channel).second.first; 

                uint64_t EVTno = header->GetEventno();

                // std::cout << "Event " << EVTno << ": Layer " << layer_id 
                //         << ", x=" << xpos << ", y=" << ypos 
                //         << ", Name=" << city << ", SN=" << det_sn 
                //         << ", Thickness=" << thickness << std::endl;
                
                de_dx = 0;
                de_dx = lisaAnaItem.Get_channel_energy_MWD()/thickness;
                //add theta calculation 
                
                
                if (layer_id == 2) {
                
               		double r0     = 231.0;  // mm
			double theta0 = 30.0;   // deg
			double phi0   = 0.0;    // deg
			
		TVector3 center;

		center.SetMagThetaPhi(r0, theta0 * TMath::DegToRad(), phi0   * TMath::DegToRad());

		double th = theta0 * TMath::DegToRad();
		double ph = phi0   * TMath::DegToRad();

		TVector3 eTheta(cos(th) * cos(ph),cos(th) * sin(ph), -sin(th));

		TVector3 ePhi(-sin(ph), cos(ph), 0);

		const double pitch = 5.7;  // mm



		const double xLocal = static_cast<double>(xpos - 2);
		const double yLocal = static_cast<double>(ypos - 2);

		const double u = xLocal * pitch;
		const double v = yLocal * pitch;

		TVector3 p = center + u * eTheta - v * ePhi;


		TVector3 pColumn = center + u * eTheta;

		laboratory_angle = p.Theta() * TMath::RadToDeg();
                }
                
                if (layer_id == 1) {
                
                	double r0     = 218.0;  // mm
			double theta0 = 45.0;   // deg
			double phi0   = 0.0;    // deg
			
		TVector3 center;

		center.SetMagThetaPhi(r0, theta0 * TMath::DegToRad(), phi0   * TMath::DegToRad());

		double th = theta0 * TMath::DegToRad();
		double ph = phi0   * TMath::DegToRad();

		TVector3 eTheta(cos(th) * cos(ph),cos(th) * sin(ph), -sin(th));

		TVector3 ePhi(-sin(ph), cos(ph), 0);

		const double pitch = 5.7;  // mm



		const double xLocal = static_cast<double>(xpos - 2);
		const double yLocal = static_cast<double>(ypos - 2);

		const double u = xLocal * pitch;
		const double v = yLocal * pitch;

		TVector3 p = center + u * eTheta - v * ePhi;


		TVector3 pColumn = center + u * eTheta;

		laboratory_angle = p.Theta() * TMath::RadToDeg();
		}
                
                //


                if (lisa_config->GainMatchingLoaded())
                {
                    energy_GM = 0;
                    std::map<std::pair<int,std::pair<int,int>>, std::pair<double,double>> GM_coeffs = lisa_config->GainMatchingCoefficients();
                    std::pair< int, std::pair<int,int> > detector_lxy = std::make_pair( layer_id, std::make_pair(xpos, ypos) );

                    /*
                    std::cout << "Contents of GM_coeffs:" << std::endl;
                    for (const auto& entry : GM_coeffs) 
                    {
                        std::cout << "Key: (" << entry.first.first << ", (" << entry.first.second.first << ", " << entry.first.second.second << "))";
                        std::cout << " Value: (" << entry.second.first << ", " << entry.second.second << ")" << std::endl;
                    }
                    */
                    
                    if (auto result_find_GM = GM_coeffs.find(detector_lxy); result_find_GM != GM_coeffs.end()) 
                    {
                        std::pair<double,double> coeffs = result_find_GM->second; //find returns an iterator over the pairs matching key
                        slope = coeffs.first;
                        intercept = coeffs.second;
                        
                        energy_GM = intercept + slope*lisaAnaItem.Get_channel_energy(); 

                        //std::cout<< " Energy GM - in loop " << "\n";
                    }
                    
                }

                if (lisa_config->GainMatchingMWDLoaded())
                {
                    energy_MWD_GM = 0;
                    de_dx_GM = 0;
                    std::map<std::pair<int,std::pair<int,int>>, std::pair<double,double>> GM_MWD_coeffs = lisa_config->GainMatchingMWDCoefficients();
                    std::pair< int, std::pair<int,int> > detector_lxy = std::make_pair( layer_id, std::make_pair(xpos, ypos) );
                    

                    if (auto result_find_GM_MWD = GM_MWD_coeffs.find(detector_lxy); result_find_GM_MWD != GM_MWD_coeffs.end()) 
                    {
                        std::pair<double,double> coeffs = result_find_GM_MWD->second;
                        slope_MWD = coeffs.first;
                        intercept_MWD = coeffs.second;
                        
                        energy_MWD_GM = intercept_MWD + slope_MWD*lisaAnaItem.Get_channel_energy_MWD(); 
                        de_dx_GM = (intercept_MWD + slope_MWD*lisaAnaItem.Get_channel_energy_MWD())/thickness; 

                        //std::cout<< " Energy GM - in loop " << "\n";
                    }
                    
                }

                //if (lisa_config->GainMatchingdEdXLoaded())
               //{
                    //de_dx_GM = 0;
                    //std::map<std::pair<int,std::pair<int,int>>, std::pair<double,double>> GM_dEdX_coeffs = lisa_config->GainMatchingdEdXCoefficients();
                    //std::pair< int, std::pair<int,int> > detector_lxy = std::make_pair( layer_id, std::make_pair(xpos, ypos) );
                    

                   // if (auto result_find_GM_dEdX = GM_dEdX_coeffs.find(detector_lxy); result_find_GM_dEdX != GM_dEdX_coeffs.end()) 
                        //std::pair<double,double> coeffs = result_find_GM_dEdX->second;
                        //slope_dEdX = coeffs.first;
                        //intercept_dEdX = coeffs.second;
                        
                        //de_dx_GM = intercept_dEdX + slope_dEdX*de_dx; 
                        
                        
                        
                        //de_dx_GM = (intercept_MWD + slope_MWD*lisaAnaItem.Get_channel_energy_MWD())/thickness; 
                        

                        //std::cout<< " Energy dedx - in loop " << "\n";
                    //}
                    //std::cout << " de_dx : " << de_dx << " de_dx_gm : " << de_dx_GM << "\n";
                
                //}

                // std::cout << "LAYER :: " << layer_id << std::endl;
                // std::cout << "LISA X pos :: " << xpos << std::endl;
                // std::cout << "LISA Y pos :: " << ypos << std::endl;

                auto & entry = lisaCalArray->emplace_back();

                entry.SetAll(
                    lisaAnaItem.Get_br_t(),
                    lisaAnaItem.Get_br_id(),
                    lisaAnaItem.Get_run_number(),
                    lisaAnaItem.Get_board_id(),
                    layer_id,
                    city,
                    xpos,
                    ypos,
                    thickness,
                    laboratory_angle,
                    lisaAnaItem.Get_channel_energy(),
                    lisaAnaItem.Get_channel_energy_MWD(),
                    lisaAnaItem.Get_trace_febex(),
                    //lisaAnaItem.Get_trace_MWD(),
                    lisaAnaItem.Get_trace_x(),
                    energy_GM,
                    energy_MWD_GM,
                    de_dx,
                    de_dx_GM,
                    lisaAnaItem.Get_board_event_time(),
                    lisaAnaItem.Get_channel_time(),
                    EVTno,
                    lisaAnaItem.Get_pileup(),
                    //lisaAnaItem.Get_pileup_MWD(),
                    lisaAnaItem.Get_overflow()
                    //lisaAnaItem.Get_overflow_MWD()
                );
                //c4LOG(info,"event num: "<< EVTno);

            }
            else c4LOG(warn, "Unmapped data? Board: "  << unmapped_channel.first << " Channel: " << unmapped_channel.second);

        }


    }
}

void LisaAna2Cal::FinishEvent()
{

}

void LisaAna2Cal::FinishTask()
{
}
