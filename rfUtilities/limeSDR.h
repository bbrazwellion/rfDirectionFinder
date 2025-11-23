// limeSDR.h - Declaration
// Class Intended to Represent The LimeSDR Hardware
// Purpose Of Class Is To Configure LimeSDR and Read IQ Values From Detected RF Signals
// Written by Brandon Braswell
// Last Updated: 10/14/2025

#ifndef PIDSRF_LIMESDR_H
#define PIDSRF_LIMESDR_H
#include <string>
#include <map>
#include "LimeSuite.h"
#include <vector>

class limeSDR {
public:
    // Constructor
    explicit limeSDR(std::string inputFile); //Requires Input File To Define Configuration Parameters For The Radio

    // Destructor
    ~limeSDR(); // Destructor declaration

    // Public Methods and Variables
    // Getter Methods For Read Only Access To Class Member Variables:
    const double& getCenterFrequency() const {return centerFrequency;} //Returns Copy Of Value of Center Frequency
    const double& getSampleRate() const {return sampleRate;} //Returns Copy of Sample Rate
    const lms_info_str_t* getDeviceList() const {return deviceList;} //Returns LimeSDR Device List Of Detected Connected Devices
    const lms_stream_t& getStream() const {return stream_id;} //Returns A Constant Reference - No Modification Read Only

    void callStack(); // Public Callstack Function For Kicking Off SDR Configurations And Setting Up RF Streams


private:
    //Private Variables
    int  channel;      // Configuration Channel (Should Be 0 ForRx)
    int  deviceNumber; // Number Of LimeSDR Devices Connected
    int  deviceIndex;  // Index Of LimeSDR Device That Matches The Provided Serial Number
    int  bufferSize;   // IQ Data Buffer For LimeSDR Measurements
    int  fileID;       // LockFileID That Prevents Multiple API Calls From Stepping On Each Other (Multiple Exec's Use This Class)

    bool limeLocked;   // Boolean To Denote That This Instance Of The limeSDR Class (There Are 2 Radios) Has Limelock And Can Proceed With Enumeration / Configuration

    double centerFrequency; // Center Tuning Frequency in Hz - From Input File
    double sampleRate;      // Sample Rate in Samples per Second - From Input File
    double lpfBandwidth;    // Low Pass Filter Bandwidth (Hz) Around Center Frequency - From Input File
    double normalizedGain;  // Ratio: 0-1 Thats Sets The Gain Values Of Total Amplification Chain - From Input File

    float throughputVsLatency; // Ratio: 0-1, Sets The Optimization Preference From Data Throughput Maximization, To Latency Minimization

    std::string configFilePath; // Filepath To The SDR Configuration File - User Defined On Class Init
    std::string SDR_SN; // Serial Number of Unit - From Actual HW, But Cross Referenced To Value Provided In The Input File
    std::string SDR_Type; // Antenna Type (Assigned Functionality: Directional or Omni)  - From Input File
    std::string sampleMode; // Single or Muli - Determines If There Is Frequency Hopping For Target Tracking

    std::map<std::string, std::string> rawVariableValues; //Raw Variable - Value Pairs  - From Input File

    std::vector<double> centerFrequencies; // Center Tuning Frequencies For Multi Target Track Mode

    lms_device_t* device;   // Pointer For LimeSDR Device, Need This To Eliminate Unnecessary API Calls Between Functions
    lms_info_str_t* deviceList; //Pointer For Device List That Is Connected To The Computer
    lms_stream_t stream_id; // Datastream From The LimeSDR (Really A Data Structure)

    //Private Methods
    void loadInputFile(std::string inputFile); //Loads Lime SDR Parameter Input File To Set Class Variables - From Utilities
    void setInputs(); //Takes Raw Inputs From loadInputFile And Sets Values For Class Variables - rawVariableValues Must Be Populated
    void acquireLimeLock(); //Generates Lock File To Prevent Instances Of limeSDR From Stepping On Each Other (Calling LimeSuite API Enumeration)
    void releaseLimeLock(); //Releases Lock File - Essentialy Allowing Others To Use LimeSuite API W
    void configureSDR(); //Gets SDR Ready For RF Detection: Set Parameters, Perform Calibration, etc.
    void startRFStream(); //Start Stream Of RF Measurements
};
#endif //PIDSRF_LIMESDR_H