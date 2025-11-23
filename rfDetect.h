// rfDetect.h - Declaration
// Class Intended To Read and Perform DSP on LimeSDR Datastreams - Ultimately Passing Suspected Targets to RFDetect
// Written by Brandon Braswell
// Last Updated: 10/17/2025

#ifndef PIDS_RF_RFDETECT_H
#define PIDS_RF_RFDETECT_H
#include "LimeSuite.h"
#include<vector>
#include<complex>
#include <map>
#include "./rfUtilities/rfUtilities.h"
#include<chrono>
#pragma once
#include <arpa/inet.h>    // inet_pton()
#include <cstdint>


class rfDetect {
public:
    // Constructor
    explicit rfDetect(std::string filePath);  //Requires Input File To Define Configuration Parameters For The Class

    // Destructor
    ~rfDetect(); // Destructor declaration

    //Public Getter Functions
    const std::vector<double>* readPSDBuffer() const {return psdData_;} //Return Constant Reference To PSD Buffer

    //Public Functions
    void runDetectionLoop(lms_stream_t stream_id, float samplingFreq, float centerFreq); //Main RF Detection Loop

private:
    //Private Member Variables
    int buffer_size; //Buffer Size Of The RF Read
    int samplesRead; //Number Of Samples Read From LimeSDR For One Collection - 0 Means Something Went Wrong
    int monitorPortNumber; //Specified Port Number For TCP Connection - Toggled By monitorData Below
    int rfTrackPortNumber; //Specified Port Number For TCP Connection To RF Track
    int connectionsAllowed; //Number Of Client Connections Allowed For The TCP Connection (If Toggled On)
    int clientCounter; //Counter Variable To Ensure All Clients Have Connected Before Executing Function Calls
    int continuousFrames; //User Input For The Minimum Required Amount Of Continuous Frames Needed For A Signal To Be Considered A Valid Detection
    int elementIndex; //Used For Detected Frequency Search - Represents A Unique Index In An Array Of Detected Signals

    double minDetectionThreshold; //User Input Value In dB/Hz Above The Noise Floor For A Valid Detection
    double noiseFloor; //User Input Calibrated Value In dB/Hz Representing The Noise Floor Of The Operational Environment

    std::complex<double> sum; //Intermediate Variable Used For The Calculation Of The IQ Average To Be Removed From The Raw IQ Data
    std::complex<double> averageValue; //Intermediate Variable Representing The IQ Average To Be Removed From The Raw IQ Data

    bool monitorData; //Flag That Indicates We Should Open Up A Socket Connection For External Data Monitoring Utilities
    bool passToTrack; //Flag Indicating That We Need To Pass Messages To RF Track - Should Only Be False For Development / Debugging
    bool allClientsConnected = false; //Flag That Indicates We Have Accepted All Connections From The Expected Number Of Clients

    std::chrono::system_clock::time_point timeStampClock; //Generic Variable Using System Time To Time Tag Data Being Transmitted Via TCP

    std::vector<int> udpConnections; //Vector To Hold The Socket Connection Identifiers For Any UDP Socket Connection That Has Been Opened
    std::vector<int> socketConnectionsTCP; //Vector To Hold The Socket Connection Identifiers - Important If There Are Multiple Clients
    std::vector<int> uniqueBinIndexes; //Holds The Unique Bin Indexes To Pass To RF Track To Avoid Unneccessary Iteration Over The PSD Bins To Find Target Frequencies
    std::vector<int> numberOfHistoricalDetections; //Vector Holding The Total LifeTime Detection Count For Each Frequency
    std::vector<int> numberOfCurrentDetections; //Vector Holding Detection Counters For N Potential Targets
    std::vector<int> numberOfPreviousDetections; //Vector Holding Detection Counters From The Previously Processed Frame

    std::vector<double> detectedFrequencies; //Vector Holding The Detected Frequencies Of Potential Targets, Unique, Elements Align With numberOfDetections Above
    std::vector<double> detectionDataConcatenated; //Used For Concatenating Detection Data Together And Sending To The Client If The Monitor Flag Is Enabled

    const std::vector<double>* freqBins_ = nullptr; //Pointer To Frequency Bins That Correspond To The FFT Data Collection in RF Util
    std::vector<std::complex<float>> buffer; //Raw IQ Data Sample Buffer - Floating Point Type
    std::vector<std::complex<double>> bufferDouble; //Raw IQ Data Converted To Double Type After Measurement
    const std::vector<std::complex<double>>* windowedIQ_ = nullptr; //Pointer To The Windowed IQ Data Buffer in RF Util
    const std::vector<std::complex<double>>* fftIQ_ = nullptr; //Declare A Pointer To The FFT Data Buffer in RF Util
    const std::vector<double>* psdData_ = nullptr; //PSD Data Post Processed From FFT IQ Data - Same As Above
    const std::vector<double>* sendDataPtr_ = nullptr; //Essentially Is Just A Copy Of One Of The Above Pointers In The Send Data Function (Reduces Complexity and Lines Of Code)

    std::string configFilePath; //Filepath To The Configuration File
    std::string monitorIPAddr; //IP Address Used To Establish TCP Connection For External Data Analysis (monitorData)
    std::string rfTrackIPAddr; //IP Address Used To Establish A TCP Connection To RF Track Exec
    std::string detectionMode; //String Specifying Which Detection Mode Should Be Leveraged For Target Tracking

    std::map<std::string, std::string> rawVariableValues; //Raw Variable - Value Pairs  - From Input File

    lms_stream_meta_t rx_metadata; //MetaData Is Essentially A DataStructure Understood By The API For LimeSuite

    rfUtilities rfUtil; //rf Utilies Object For Computing Digital Signal Processing Algorithms

    //UDP IP and Port Of Receiver Structure
    sockaddr_in dest{};

    //TCP Packet Header Structure - Compiler
    #pragma pack(push, 1) //Do Not Insert Any Padding Between The Members Of The Header Structure
    struct PacketHeader {
        uint32_t dataSize;    // Number of Bytes In Message Content
        uint16_t dataType;    // Defines What Data Is About To Be Sent
        uint64_t timeStamp;   // Timestamp Associated With The Data
    };
    #pragma pack(pop) //Restore The Compilers Previous Structue Alignment Once This Is Defined

    PacketHeader TCPheader;  //Initiate An Instance Of The Header Structure Defined Above (We Should Only Need 1 For Now)


    //Private Methods
    void setInputs(); //Read and Parse User Defined Input Data File And Populate Member Variables
    void startUDPSocket(const int& portNumber, const std::string& connectionMessage); //Setup UDP Connection For TCP Write To RF Detect
    void startTCPSocketConnection(const std::string& ipAddr,const int& portNumber, const std::string& connectionMessage); //Setup Socket Connection Based On User Provided Inputs
    void sendTCPData(int dataSource); //Broadcast Data Over TCP Binary Messages - Will Only Run If MonitorData Is Toggled On
                                      //dataSource 1 = FFT Frequency Bin Values, dataSource 2 = PSD Data of FFT

    void sendUDPData(); //Publish UDP Data To Local Port That Is Being Monitored By RFTrack
    void readData(lms_stream_t stream_id, bool firstCall); //Read IQ Data From LimeSDR Data
    void deMean(); //De-Mean Raw IQ Data To r
    void processPSDFrame(bool firstCall, float samplingFreq, float centerFreq); //Process The Power Spectral Density From The Collected IQ Data
    void processDetections(bool firstCall); //Process RF Detections From The Collected PSD Data

};
#endif //PIDS_RF_RFDETECT_H