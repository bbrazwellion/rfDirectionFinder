// cubeOrange.cpp - Implementation
// Class Is Intended To Interact With The CubeOrange Flight Controller In A Read Only Fashion -
// Primarily To Receive Heading Angles To Correlate With RF Measurements
// Written by Brandon Braswell
// Last Updated: 11/04/2025

// Parameterized constructor definition
#include "cubeOrange.h"
#include "../Utilities/ioUtilities.h"
#include <mavsdk/mavsdk.h>
#include <mavsdk/plugins/telemetry/telemetry.h>
#include <iostream>
#include <thread>
#include <chrono>
#include <mavsdk/component_type.h>     // <-- ensure this
#include <mavsdk/plugins/action/action.h>
#include <mavsdk/plugins/mavlink_passthrough/mavlink_passthrough.h>
#include <mavsdk/mavlink_include.h>

using namespace mavsdk;

cubeOrange::cubeOrange(std::string filePath): mavsdk(mavsdk::Mavsdk::Configuration{ mavsdk::ComponentType::GroundStation }) { // Member initializer list
    configFilePath = filePath; //Set The Private Variable For The Provided File Path
    rawVariableValues = readInputFile(configFilePath); //Parse The Raw Var / Val Pairs From The Config File
    setInputs(); //Populate The Member Variables From The Raw Inputs
    connect(); //Connect To The Cube Orange
} //End Of Constructor


// Destructor
cubeOrange::~cubeOrange() {

} //End Of Destructor

void cubeOrange::setInputs () {
    //Read RF Detect Inputs From User Defined Input File
    deviceSerialAddress = rawVariableValues["deviceSerialAddress"]; //Already A String
    updateRate = std::stof(rawVariableValues["updateRate"]); //Need To Convert To Float Ty
    //setenv("MAVSDK_LOG_LEVEL", cubeOrangeLogLevel.c_str(), 1); // Set MAVSDK Log Level - Built In Logger For API - Needs Fixing
}

void cubeOrange::connect() {
    //Connect To The Cube Orange And Perform Basic Configuration And Calibrations
    //Might Need To Bypass This Functionality When We Integrate This Into The Fully System
    auto result = mavsdk.add_any_connection(deviceSerialAddress); //Connect To The CubeOrange

    if (result != ConnectionResult::Success) { //This Will Trigger If There Are No Devices Connected
        std::cerr << "Connection Failed: " << result << std::endl;
        connected = false;
        return; //Kill The Function - Fails
    } //endIF - Outright Connection Failure Check

    std::cout << "Waiting for CubeOrange System..." << std::endl;
    for (int i = 0; i < 10 && mavsdk.systems().empty(); ++i) { //Iterate Over The Detected Devices Until One Communicates Back
        std::this_thread::sleep_for(std::chrono::seconds(1)); //Sleep For An Arbitrary Period Of Time
    } //end- Device Iteration

    if (mavsdk.systems().empty()) {//No Systems Came Online - Return False And Kill The Method
        std::cerr << "No System Found!" << std::endl;
        connected = false;
        return;
    } //End No Device Registered Failure Check

    // Set ATTITUDE Message Update Interval
    system = mavsdk.systems().at(0); //Use The First Detected Device
    MavlinkPassthrough passthrough(system); //Create The Pass Through To Send The Message
    set_message_rate(passthrough, MAVLINK_MSG_ID_ATTITUDE, updateRate); //Based On User Defined Update Rate - Hz

    //initiateMagCal(system); //Calibrate The Compass

    telemetry = std::make_unique<mavsdk::Telemetry>(system); //Initialize System Telemetry Stream


    // It Is Recommended That We Give The System 1-2 Seconds To Update
    std::this_thread::sleep_for(std::chrono::seconds(1)); //Sleep For One Second
    connected = true;
    std::cout << "Connected once to CubeOrange" << std::endl;
}


bool cubeOrange::initiateMagCal(std::shared_ptr<System> system){
    //Calibrate The Cube Orange Compass For Heading Computations - Copied This Code From The Internet
    //Need To Better Understand What This Actually Does
    MavlinkPassthrough mavlink(system); //Pass Through Is Plugin That Allows You To Send Messages To The System
    constexpr uint16_t MAV_CMD_PREFLIGHT_CALIBRATION = 241; //Pre-Flight Calibration Command ID

    mavlink_command_long_t cmd{}; //Initialize The Command Data Structure
    cmd.target_system = 1; //Identifier For The Main Flight Controller System
    cmd.target_component = 1; //AutoPilot Identifier For The Target System
    cmd.command = MAV_CMD_PREFLIGHT_CALIBRATION; //Command ID
    cmd.param1 = 0; //Gyro Calibration
    cmd.param2 = 0; //Accelerometer Calibration
    cmd.param3 = 0; //Barometer Calibration
    cmd.param4 = 0; //Airspeed Calibration
    cmd.param5 = 1; //Magnetometer Calibration
    cmd.param6 = 0; //RC Calibration
    cmd.param7 = 0; //CompassMot / Throttle Calibration

    mavlink_message_t msg; //Create A New Message To Send To The Flight Controller
    mavlink_msg_command_long_encode(255, 190, &msg, &cmd);

    //Use The Currently Supported (Deprecated) API Safely - Need To Revisit This, I Feel Like This Isnt The Most Recent
    //API, Despite The Git Repo Matching The Latest Release
    #pragma GCC diagnostic push
    #pragma GCC diagnostic ignored "-Wdeprecated-declarations"
    mavlink.send_message(msg);
    #pragma GCC diagnostic pop

    std::cout << "Sent MAV_CMD_PREFLIGHT_CALIBRATION (Magnetic Cal Only)." << std::endl;
    return true;
}

void cubeOrange::set_message_rate(MavlinkPassthrough& passthrough, uint16_t message_id, float hz) {
    //I Am Not Totally Sure If This Is The Right Command ID For Heading
    const float interval_us = 1e6f/hz; //Hz
    mavlink_message_t msg;
    mavlink_msg_command_long_pack(
        passthrough.get_our_sysid(),
        passthrough.get_our_compid(),
        &msg,
        passthrough.get_target_sysid(),
        passthrough.get_target_compid(),
        MAV_CMD_SET_MESSAGE_INTERVAL,
        0,
        message_id,
        interval_us,
        0, 0, 0, 0, 0
    );
    #pragma GCC diagnostic push
    #pragma GCC diagnostic ignored "-Wdeprecated-declarations"
    passthrough.send_message(msg);
    #pragma GCC diagnostic pop
    std::cout << "Message Rate Set To " << hz << "Hz" << std::endl;
}


float cubeOrange::getHeadingAngle() {
    if (!connected || !telemetry) {
        std::cerr << "Not connected.\n";
        return 0.0f;
    } //endIF - Failure Check

    // wait briefly to allow latest telemetry to update
    std::this_thread::sleep_for(std::chrono::milliseconds(200));

    auto heading = telemetry->heading(); //Pull The Heading From The Telemetry Buffer (Last Registered Entry)
    if (!std::isnan(heading.heading_deg)) { //Return The Heading As A Floating Point If Its NaN
        return static_cast<float>(heading.heading_deg);
    }

    //Keep This Here Is As A Helper If We Want To Get Heading
    // fallback to yaw if heading missing
    //auto euler = telemetry->attitude_euler();
    //float yaw_deg = static_cast<float>(euler.yaw_deg);
    //if (yaw_deg < 0) yaw_deg += 360.0f;
    //return yaw_deg;
}


