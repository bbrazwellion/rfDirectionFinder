// rfTrack.h - Declaration
// Class Is Intended To Process Detections From RF Detect, And Use Heading Angles From The Flight Controller To Perform Direction Finding
// For The Signals Of Interest
// Written by Brandon Braswell
// Last Updated: 10/29/2025

#ifndef PIDS_RF_RFTRACK_H
#define PIDS_RF_RFTRACK_H

#include <string>
#include <complex>
#include <map>
#include <vector>
#include "LimeSuite.h"
#include <netinet/in.h>   // sockaddr_in, htons()
#include "../rfUtilities/rfUtilities.h"
#include "cubeOrange.h"
class rfTrack {
public:
    // Constructor
    explicit rfTrack(std::string filePath);  //Requires Input File To Define Configuration Parameters For The Class

    // Destructor
    ~rfTrack(); // Destructor declaration

    void runInitialTrackingLoop(lms_stream_t stream_id, float samplingFreq, float centerFreq); //Initial Detection And Track Main CallStack
    void runContinuousTrackingLoop(lms_stream_t stream_id, float samplingFreq, float centerFreq); //Continuous Tracking Algorithm

private:

    void setInputs(); //Read and Parse User Defined Input Data File And Populate Member Variables
    void populateBearingAngles(); //Populate Fake Bearing Angles For The Stub Implementation
    void setupUDPSocket(const int& portNumber, const std::string& connectionMessage); //Starts UDP Socket Connection Read From Port Being Published To From RFDetect
    void readDetectionData(); //Read And Process Raw Detection Data Over The Socket Connection Sent Via UDP Protocol
    void readIQData(lms_stream_t stream_id, bool firstCall); //Read IQ Data From The LimeSDR With Direction Antenna
    void deMean(); //De-Means The FFT IQ Sample Set To Remove DC Offset About The Center Frequency
    void processPSDFrame(bool firstCall, float samplingFreq, float centerFreq, int binIndex); //Calculate PSD From Raw IQ Data From The Lime SDR
    double getAngle(int iterationIndex); //Get The Current Bearing Angle From The Flight Controller


    int rfDetectPort; //Port To Be Used For UDP Connection To RF Detect
    int socketID; //Integer Identifier For UTP Socket That Was Opened On Local Port
    int buffer_size; //Buffer Size Of The RF Read (IQ Samples)
    int samplesRead; //Number Of Samples Read From The LimeSDR On A Collection Pull
    int iterationCounter; //Counter Used For Controlling Initialization Flag Logic
    int binIndex; //Index Of The Bin That Corresponds To Our Primary Detection Frequency


    int angularIndex; //Index Corresponding To The Bearing Angle Associated With The Peak PSD Value

    double maxValue; //Corresponds To The Maximum PSD Value In The Given Seep
    double detectionTimeout; //User Defined Time To Pause Before Reading Detection Data If None Is Received
    double HeadingAngleOld; //Heading Angle Output From The Cube Orange (Or Stub, Depending On Flag) On N-1 Iteration
    double HeadingAngleCurrent; //Recently Measured Heading Angle (This Iteration)
    double convergedHeading; //Most Likely Heading To The Target
    double headingConvergenceThreshold; //Degrees - Magnitude +/- Heading Tolerance From Commanded To Start Continuous Tracking
    double initialSweepAngleThreshold; //Net Angular Coverage For Initial Circular Sweep At The Beginning Of The Mission Profile
    double sweepAngleThreshold; // Degrees - Magnitude +/- Relative The Aircraft's Current Heading
    double expansionAngleIncrement; //Degrees - How Much To Expand The Search If A Target Is Not Identified
    double rateOfChangeThreshold; //DB/Hz Per Angle Across The Sweep - Will Trigger A Bearing Angle Convergence Prediction
    double detectionPowerPSD; //DB/Hz Trigger Threshold For A Track

    double leftSweepBound; //Counter Clockwise Angle That Defines The Edge Of The Sweep
    double rightSweepBound; //Clockwise Angular Bound That Defines The Edge Of The Sweep
    double deltaAngle; //Relative Difference Between Current Angle And The Heading Angle Measured In The Last Iteration
    double totalRotation; //Total Net Rotational Counter (Updates Per Iteration)
    double headingError; //Difference Between Where The Aircraft Was Commanded To Turn To And Where Is Is Currently Based On FC Measurement
    double SweepAngleStart; //Stores The Initial Heading Angle Prior To Sweep For Ease Of Calculation


    std::complex<double> sum; //Intermediate Variable Used For The Calculation Of The IQ Average To Be Removed From The Raw IQ Data
    std::complex<double> averageValue; //Intermediate Variable Representing The IQ Average To Be Removed From The Raw IQ Data

    char rawDetectDataBuffer[512]; //Buffer For Raw Detection Data Being Passed Over A Local Port Via UDP - Over Allocating For Now

    std::string configFilePath; //Path To Configuration File That Sets RF Track Parameters
    std::string rfDetectIPAddr; //IP Address To RF Detect Module For TCP Connection

    const std::vector<double>* DownSampledPSDData_ = nullptr; //DownSampled Data To Pass To Client Connection In RFUtil
    const std::vector<double>* DownSampledBinData_ = nullptr; //DownSampled Data To Pass To Client Connection In RFUtil

    std::map<std::string, std::string> rawVariableValues; //Raw Variable - Value Pairs  - From Input File

    std::vector<std::complex<float>> buffer; //Raw IQ Data Sample Buffer - Floating Point Type

    std::vector<std::complex<double>> bufferDouble; //Raw IQ Data Converted To Double Type After Measurement
    std::vector<double> sweepAngleBuffer; //Holds The Sweep Angle Vector For The Current Tracking Iteration
    std::vector<double> sweepPSDBuffer; //Holds The PSD Values From The Sweep (Used To Find Either Peak Signal Or Calculate Rate Of Change)
    std::vector<double> stubBearingAngles; //Fake Bearing Angles From The Stub Implementation
    std::vector<double> rfDetectData; //Data Read Over UDP From RF Detect (Contains Detection Information, Counters, etc.)

    bool useTelemetryStub; //Flag To Indicate Class Should Prepopulate Large Vector Of Circular Angles - Should Only Be Used For Development
    bool initialBearingFlag; //Flag Indicating We Have Or Have Not Processed The Initial Bearing Calculation
    bool initialDetectionFlag; //Flag Indicating We Have Received Detection Data
    bool initialHeadingAchieved; //Flag To Indicate That The Aircraft Has Oriented To Commanded Heading From The Initial Detection Loop
    bool halfSweepAchieved; //Flag To Indicate We Have Completed 1/2 Of Our Intended Sweep
    bool wholeSweepAchieved; //Flat To Indicate That We Have Not Completed A Full Sweep - May Not Be Necesssary TO


    //UDP IP and Port Of Receiver Structure
    sockaddr_in recvAddr{};

    //UDP IP Receiver DataStructure
    sockaddr_in senderAddr{}; //Sender Information DataStructure Init
    socklen_t senderLen; //Variable For How Large The Data Structure Is
    ssize_t bytesReceived; //Number Of Bytes Received Per UDP Message Read
    size_t numFloats; //Number Of Floating Point Values Received In The Given Message

    rfUtilities rfUtil; //RF Utilities Class For RF Data Processing - FFT, PSD, Freq Bin Calculation, Etc.
    lms_stream_meta_t rx_metadata; //MetaData Is Essentially A DataStructure Understood By The API For LimeSuite

    cubeOrange cube1;




};
#endif //PIDS_RF_RFTRACK_H