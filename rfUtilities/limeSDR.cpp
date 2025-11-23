// Utilities.cpp - Implementation
// Lime Software Define Radio Class
// Responsible For Collection And Dissemination Of Digitize RF Measurements From The SDR
// Written by Brandon Braswell
// Last Updated: 10/15/2025
#include <string>
#include <map>
#include <iostream>
#include <sys/file.h>   // for flock()
#include <fcntl.h>      // for open(), O_CREAT, O_RDWR
#include <unistd.h>     // for close()
#include <thread>
#include <chrono>
#include "limeSDR.h"
#include "LimeSuite.h"
#include "../Utilities/ioUtilities.h"

// Parameterized constructor definition
limeSDR::limeSDR(std::string filePath) { // Member initializer list
    configFilePath = filePath; //Set The Private Variable For The Provided File Path
    rawVariableValues = readInputFile(configFilePath); //Parse The Raw Var / Val Pairs From The Config File
    setInputs(); //Populate The Member Variables From The Raw Inputs
    limeLocked = false; //Initialize To False By Default - Call Stack Will Determine If Class Controls The Lockfile
} //End Of Constructor

// Destructor
limeSDR::~limeSDR() {
    //Remove Files And Tear Down SDR Here
} //End Of Destructor

void limeSDR::setInputs() {
    //Populate Class Member Variables From Raw Inputs Derived From InputFile (From Utilities)
    SDR_SN = rawVariableValues["SDR_SN"]; //Should Already Be A String
    SDR_Type = rawVariableValues["SDR_Type"]; //Should Already Be A String
    sampleMode = rawVariableValues["sampleMode"]; //Should Already Be A String
    channel = std::stoi(rawVariableValues["channel"]); //Needs To Be Converted From String to Int
    sampleRate = std::stod(rawVariableValues["sampleRate"]); //Needs To Be Converted From String to Float
    lpfBandwidth = std::stod(rawVariableValues["lpfBandwidth"]); //Needs To Be Converted From String to Float
    normalizedGain = std::stod(rawVariableValues["normalizedGain"]); //Needs To Be Converted From String to Float
    bufferSize = std::stoi(rawVariableValues["bufferSize"]); //Needs To Be Converted From String To Integer
    throughputVsLatency = std::stof(rawVariableValues["normalizedGain"]); //Needs To Be Converted From String To Float (Simple Decimal)

    //Determine Whether We Should Read In A Singular Value, Or Populate A Vector For Center Frequencies & Bandwidth
    if (sampleMode.find("Multi") != std::string::npos) { //This Should Be A Vector - Remember This Will Hit True Not False
        centerFrequencies = parseVectorFromString(rawVariableValues["centerFrequencies"]); //Populate Vector
    } //endIF - Multiple Center Frequency Check
    else { //This Should Be A Singular Value
        centerFrequency = std::stof(rawVariableValues["centerFrequency"]); //Center Frequency Of The SDR Tune
    } //endElse - Multiple Center Frequency Check
} //End Of Method

void limeSDR::acquireLimeLock() {
    //Generate A Lockfile To Make Sure Multiple LimeSuite API's Do Not Step On Each Other During Enumeration
    fileID = open("/tmp/limesuite_lock", O_CREAT | O_RDWR, 0666); //Attempt To Open The LockFile

    if (fileID == -1) { //Failed To Open The Lockfile, API Enumerations Should Be Locked
        limeLocked =  false;
    }

    else if (flock(fileID, LOCK_EX) == -1) {//Call To Flock Itself Actually Failed
        limeLocked =  false;
    }
    else { //This Class Instance Owns The Lock File And Can Proceed
        limeLocked = true;
    }
}

void limeSDR::releaseLimeLock() {
    flock(fileID, LOCK_UN); //Release The LockFile
    close(fileID); //Close The Lock File
}

void limeSDR::callStack() {
    //Callstack Kicks Off Private Methods For Device Detection, Configuration, and Setting Up RF Streams
    acquireLimeLock(); //First Attempt To Acquire The LimeLock, Which Prevents API Enumeration Calls From Stepping On Each Other Between limeSDR Classes
    if (limeLocked) {
        //This Class Instance Has Control Over The LockFile And Can Proceed
        configureSDR(); //Detect And Configure The LimeSDR Device Based On The Serial Number And RF Parameters Provided In The Input File
        startRFStream(); //Start Receiving IQ Data From The LimeSDR
        releaseLimeLock(); //Release The Lock File And Allow Other Class Instances To Startup
    } //endIF - Lockfile Owned Check
    else{ //This Class Instance Does Not Own The Lockfile, We Must Wait Until It Is Released
        std::cout << "LimeSuite API Enumeration And Setup Is Being Used By Another Class Instance: Waiting 1 Second Before Retry" << std::endl;
        while (!limeLocked) {//While The File Is Locked, Continuously Wait 1 Second And Then Retry
            std::this_thread::sleep_for(std::chrono::seconds(1)); //1 Second Wait
            acquireLimeLock(); //Re-Attempt To Take Control Of The Lock
            if (limeLocked) {
                //This Class Instance Has Control Over The LockFile And Can Proceed
                configureSDR(); //Detect And Configure The LimeSDR Device Based On The Serial Number And RF Parameters Provided In The Input File
                startRFStream(); //Start Receiving IQ Data From The LimeSDR
                releaseLimeLock(); //Release The Lock File And Allow Other Class Instances To Startup
            } //endIF - Lockfile Owned Check
            else { //File Is Still Locked
                std::cout << "Re-trying..." << std::endl;
            } //endElse - LimeLock Still Not Released Check
        } //endWhile - LimeLock De-Confliction
    }//endElse - Failed To Take Control Of The LimeLock
}


void limeSDR::configureSDR() {
    //Purpose Of This Function Is To Connect To The LimeSDR, Perform Health Checks, and Get The Devic Ready For Detection
    //First - Connect To The Device Based On The Serial Number Contained Within The Configuration File
    deviceIndex = 999; //Set A Value For Device Index For Error Handling Logic In Case A True Value Is Not Determined
    deviceNumber = LMS_GetDeviceList(nullptr); //Variable For Number Of Detected Devices
    if (deviceNumber <= 0) { //Throw Error And Return If There Are No Devices Detected / Connected
        std::cerr << "No devices found." << std::endl;
        return; //Terminate The Function
    } //endIF - Devices Connected Check

    //Now That There Are Devices Detected - Get The Information Of Each Device Connected
    deviceList = new lms_info_str_t[deviceNumber]; //Allocate Memory For The Device List Settings
    if (LMS_GetDeviceList(deviceList) != deviceNumber) { //Get The Device List Strings, Throw Errors If Unsuccessful
        std::cerr << "Error getting device list." << std::endl;
        return; //Terminate The Function
    } //endIF - Attempt To Get Device List

    std::cout << "Found " << deviceNumber << " LimeSDR Devices:" << std::endl; // Print How Many Devices Were Discovered

    device = nullptr; //Initialize Device Pointer
    for (int i = 0; i < deviceNumber; i++) { //Iterate Over The Devices And Collect Their Device Info Strings
        std::string device_info(deviceList[i]); //Get Device Info String For The Device
        if (device_info.find(SDR_SN) != std::string::npos) { //Serial Number Matches Input File Connect To This Device
            if (LMS_Open(&device, deviceList[i], NULL) != 0) { //Attempt To Open Device
                std::cerr << "ERROR: " << LMS_GetLastErrorMessage() << std::endl;
                return;
            } //endIF - Failed To Open Device
            else {
                deviceIndex=i; //Set The Device Index So We Know Which SDR To Interact With
                break; //End Iteration Si
            } //endElse - Device Opened Successfully
        } //endIF - Serial Number Match
        else {
            continue; //Continue To Iterate Through The List And Search For The Device
        } //endElse - Keep Searching
    } //endForLoop - Iteration Over Devices

    if (deviceIndex == 999) { //Compare To Original Set Value To Determine If We Located The Device
        std::cerr << "Did Not Locate The Device Corresponding To The Serial Number Provided In The Input File" << std::endl;
        return;
    } //endIF - Checking To See If Device Was Located

    //Now That We Have Connected To The Correct Device, Set Up Basic Parameters As Found Set By The Input File
    //Set The Sample Rate
    if (LMS_Init(device) != 0) {
        std::cerr << "Failed to Initialize Device With Default Settings." << std::endl; //Throw Error If Unsuccessful
        return;
    } //endIF - Check For Failed Initialization

    else { //Successfully Connected To The Device
        std::cout << "Successfully Connected To LimeSDR SN: " << SDR_SN << std::endl;
    }

    // Configure the RX channel (Channel 0)
    // Note This Order MATTERS - Spent Hours Debugging This
    if (LMS_EnableChannel(device, LMS_CH_RX, 0, true) != 0 || // Enable RX channel
        LMS_EnableChannel(device, LMS_CH_TX, 0, true) !=0 || //Bug For New LimeSDR, Have To Enable This (But We Dont Have To Configure)
        LMS_SetAntenna(device, LMS_CH_RX, 0, LMS_PATH_LNAL) != 0 ||
        LMS_SetSampleRate(device, sampleRate, 0) != 0 ||
        LMS_SetLPFBW(device, LMS_CH_RX, 0, lpfBandwidth) !=0 ||
        LMS_SetLOFrequency(device, LMS_CH_RX, 0, centerFrequency) != 0 ||
        LMS_Calibrate(device, LMS_CH_RX, 0, sampleRate, 0) != 0 ||
        LMS_SetNormalizedGain(device, LMS_CH_RX, 0, normalizedGain) != 0)
        {
            std::cerr << "Failed to configure RX." << std::endl;
            return;
        } //endIF - Receive Channel Configuration
} //end Method

void limeSDR::startRFStream() {
    //Purpose Of This Function Is To Start The Stream of RF Measurement Collections
    stream_id.channel = channel; //Channel 0 Should Be Receive
    stream_id.isTx = false; //Not A Transmit Channel
    stream_id.fifoSize = bufferSize; //This Is The Buffer Size - Need 2 Columns (Real and Complex)
    stream_id.throughputVsLatency = throughputVsLatency; //Controls Configuration Bias, 1 = Highest Throughput, 0 = Lowest Latency

    // Specify the format for complex samples: 16-bit signed integers for I and Q
    stream_id.dataFmt = lms_stream_t::LMS_FMT_F32;; //For Now, Future We Need To Make Sure We Use The Right Format To Minimize Throughput Waste

    if (LMS_SetupStream(device, &stream_id) != 0) { //If We Fail To Setup The Stream (API Call)
        std::cerr << "Failed to setup stream." << std::endl;
        LMS_Close(device); //Close The Device Upon Failure
        return; //Terminate The Function
    } //endIF - Setup Stream Failure

    //Start The Stream
    LMS_StartStream(&stream_id); //Start Stream API Call -> Feed In Data Structure
    std::cout << "Streaming Started. Collecting IQ Data..." << std::endl;
} //end Method