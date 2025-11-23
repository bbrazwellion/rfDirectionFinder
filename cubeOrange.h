// cubeOrange.h - Declaration
// Class Is Intended To Interact With The CubeOrange Flight Controller In A Read Only Fashion -
// Primarily To Receive Heading Angles To Correlate With RF Measurements
// Written by Brandon Braswell
// Last Updated: 11/04/2025


#ifndef PIDS_RF_CUBEORANGE_H
#define PIDS_RF_CUBEORANGE_H
#include <string>
#include <map>
#include <mavsdk/mavsdk.h>
#include <mavsdk/plugins/telemetry/telemetry.h>
#include <atomic>
#include <memory>
#include <mavsdk/plugins/mavlink_passthrough/mavlink_passthrough.h>
using namespace mavsdk;
class cubeOrange {
public:
    // Constructor
    explicit cubeOrange(std::string filePath);//Requires Input File To Define Configuration Parameters For The Class

    // Destructor
    ~cubeOrange(); // Destructor declaration

    //Public Methods
    float getHeadingAngle(); //Get The Current Heading Angle From The Cube Orange

private:
    void setInputs(); //Sets Variable Inputs From The Configuration File
    void connect(); //Connect To The Hardware And Attempt To Get A HeartBeat Message To Prove Success
    bool initiateMagCal(std::shared_ptr<System> system); //Attempt To Calibrate The CubeOrange Heading
    void set_message_rate(MavlinkPassthrough& passthrough, uint16_t message_id, float hz); //Set The Telemetry Data Rate In The Cube Orange


    //Private Member Variables
    int buffer_size; //Buffer Size Of The RF Read
    float heading_deg; //Heading Angle Reported From The Cube Orange
    float updateRate; //Update Rate (User Input Variable) Controlling Publication Rate Of The MavLink Messages
    bool connected = false;

    std::string configFilePath; //FilePath To The Class Configuration File
    std::string deviceSerialAddress; //Serial Address For The CubeOrange Flight Controller
    std::string cubeOrangeLogLevel; //Log Level For MavSDK Internal L
    std::map<std::string, std::string> rawVariableValues; //Raw Variable - Value Pairs  - From Input File

    mavsdk::Mavsdk mavsdk;                             // Persistent MAVSDK instance
    std::shared_ptr<mavsdk::System> system;            // Persistent system pointer
    std::unique_ptr<mavsdk::Telemetry> telemetry;      // Persistent telemetry plugin


};
#endif //PIDS_RF_CUBEORANGE_H