// rfDetect.cpp - DefinitioImplemmplementation
// The Purpose Of This Class Is To Handle Reading RF Data (IQ) From LimeSDR DataStream
// - This Includes FFT / DSP Processing and Initial Determination Of Viability To Pass To RF Classify
// Written by Brandon Braswell
// Last Updated: 10/17/2025
#include "rfDetect.h"
#include "./rfUtilities/rfUtilities.h"
#include "fftw3.h"
#include "./Utilities/ioUtilities.h"
#include "LimeSuite.h"
#include <iostream>
#include <iomanip>
#include <map>
#include <complex> // Include the complex number library
#include <cstring>      // memset
#include <unistd.h>     // close()
#include <arpa/inet.h>  // inet_ntoa, htons, etc.
#include <sys/socket.h> // socket functions
#include <netinet/in.h> // sockaddr_in
#include <chrono>
#include <iterator>
#include <thread>

// Parameterized constructor definition
rfDetect::rfDetect(std::string filePath) { // Member initializer list
    configFilePath = filePath; //Set The Private Variable For The Provided File Path
    rawVariableValues = readInputFile(configFilePath); //Parse The Raw Var / Val Pairs From The Config File
    setInputs(); //Populate The Member Variables From The Raw Inputs
} //End Of Constructor

// Destructor
rfDetect::~rfDetect() {
    //Remove Files And Tear Down Class Here

} //End Of Destructor

void rfDetect::setInputs () {
    //Read RF Detect Inputs From User Defined Input File
    monitorData = convertStrtoBool(rawVariableValues["monitorData"]); //Convert From String To Boolean
    std::tie(monitorIPAddr, monitorPortNumber)  = parseConnectionInfo(rawVariableValues["monitorConnectionInfo"]); //Already A String
    connectionsAllowed = std::stoi(rawVariableValues["connectionsAllowed"]); //Need To Convert From String Into Integer
    detectionMode = rawVariableValues["detectionMode"]; //Already A String
    minDetectionThreshold = std::stod(rawVariableValues["minDetectionThreshold"]); //Need To Convert To A Double Type - dB/Hz
    noiseFloor = std::stod(rawVariableValues["noiseFloor"]); //Need To Convert To A Double Type - dB/Hz
    continuousFrames = std::stoi(rawVariableValues["noiseFloor"]); //Need To Convert To Integer Type
    passToTrack = convertStrtoBool(rawVariableValues["passToTrack"]); //Convert From String To Boolean
    std::tie(rfTrackIPAddr, rfTrackPortNumber)  = parseConnectionInfo(rawVariableValues["rfTrackConnectionInfo"]); //Already A String

    //Initialize Any Socket Connections Toggled In The Input File
    if (monitorData) { //If This Flag Is Set In The Input File, We Need To Setup A TCP Connection
        startTCPSocketConnection(monitorIPAddr,monitorPortNumber,"Connecting To Clients For Continuous Data Monitoring"); //Need To Setup A Socket Connection For Continuous External Data Monitoring Before We Do Anything
    } //endIF - monitorData Flag Check

    if (passToTrack) {//Setup A UDP Connection To The RF Track Module - Continuous Yet Asynchronus Communication
        startUDPSocket(rfTrackPortNumber, "Setting Up UDP Socket Connection To Publish Messages To RF Track");
        int c = 4;
    } //endIF - RF Track Data Transmit Check
}

void rfDetect::startUDPSocket(const int& portNumber, const std::string& connectionMessage) {
    //Start A UDP Socket Connection To The Specified Local Machine Port For Publication Of RFDetect Messages To RF Track
    std::cout << connectionMessage << std::endl;
    //Create The Socket
    udpConnections.resize(1); //Update This Logic Later If There Are More UDP Connections Added To rfDetect
    udpConnections[0] = socket(AF_INET, SOCK_DGRAM, 0); //Specify UDP Protocol (Socket Datagram)
    if (udpConnections[0] < 0) { //Failed To Create The Socket Connection
        std::cout << "Failed To Create The Socket Connection" << std::endl;
    } //endIF - Failure To Create Socket Connection Check

    //Configure The Destination Address
    dest.sin_family = AF_INET;
    dest.sin_port = htons(portNumber);

    //Convert And Set The IP Address
    int result = inet_pton(AF_INET, "127.0.0.1", &dest.sin_addr);
    if (result != 1) { //Failed To Set The IP Address For The Socket Connection
        std::cout << "Failed To Set The IP Address For The Socket Connection " << std::endl;
        return;
    } //endIF - IP Address Set Failure Check
    else { //IP Address Was Set Successfully
        std::cout << "Success: Ready To Send Detection Data Via UDP To Port: " << portNumber << std::endl;
    } //endElse - Success
}

void rfDetect::startTCPSocketConnection(const std::string& ipAddr,const int& portNumber, const std::string& connectionMessage) {
    //Purpose Of This Function Is To Set-up A Socket Connection In Which rfDetect Is The Server Side, And The Client Side
    //Is Most Likely Continuous Data Monitoring Scripts In Python
    std::cout << connectionMessage << std::endl;
    //First Set Up Socket
    //AF_INET = IPV4 Internet Protocol Family, Socket Type: SOCKSTREAM = TCP, 3 Way Handshake,etc, and 0 = Default Protocol (TCP)
    int serverFd= socket(AF_INET, SOCK_STREAM, 0); //Get The File Descriptor For The Socket Connection
    int newSocket; //Temporary Variable That Is An Identifier For A Particular Socket Connection - Will Get Stored In socketConnections Array

    //1st Arg = Which Socket You Want To Configure, SOL_SOCK = General Socket Options,
    //SO_REUSEADDR = “Allow This Socket To Bind() To An Address That’s In A TIME_WAIT State,
    int opt = 1;
    setsockopt(serverFd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)); //Enabling Re-Using Of Address

    //Define The Server Address And Ports For The TCP Connection
    sockaddr_in server_addr{};
    server_addr.sin_family = AF_INET; //IPV4 Protocol
    server_addr.sin_addr.s_addr = inet_addr(ipAddr.c_str()); //Should Be Local IP Address
    server_addr.sin_port = htons(portNumber); // Convert Port To Network Byte order

    //Bind The Socket To This Address And Port
    if (bind(serverFd, (sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        std::cerr << "Unable To Bind Socket To Provided Address And Port " << portNumber << std::endl;
        close(serverFd);
        return;
    } //endIF Failure Check

    //Now Set The Server To Listen For Connections
    clientCounter = 0; //Set This To Zero
    socketConnectionsTCP.resize(connectionsAllowed); //Pre-Allocate The Size For The Vector Holding The Socket Connection Identifiers

    while (!allClientsConnected) {
        if (listen(serverFd, connectionsAllowed) < 0) { //Number Of Allowed Connections Is Defined In The Input File
            std::cerr << "TCP Socket Listening Action Has Failed";
            return;
        } //endIF - Listening Action Failed
        else { //Actively Listening For Client Connections
            std::cout << "Waiting For All Clients To Connect Before Proceeding" << std::endl;
        } //endElse - Successful Listening Action

        // Accept A New Connection From Client
        socklen_t addrlen = sizeof(server_addr); //Accept Function Call Expects A Pointer To A Modifiable Integer
        newSocket = accept(serverFd, (struct sockaddr*)&server_addr, &addrlen); //Attempt To Accept The Socket Connection
        //^Note: The Above Line Will Hang Until The Client Connects - Important For Debugging
        socketConnectionsTCP[clientCounter] = newSocket; //Store The Socket Connection Identifier

        if (newSocket < 0) { //This Indicates A Failure, But Just Print, Continue To Listen For Connections
            std::cout << "Failed To Accept Client Connection: " << ntohs(server_addr.sin_port) << std::endl;
            return;
        } //endIF - Failure Check For Accepting Client Connection

        else { //Client Connected Successfully
            std::cout << "Client Connected: " << ntohs(server_addr.sin_port) << std::endl;
            clientCounter++; //Increment The Client Counter
        } //endElse - Client Connected

        if (clientCounter == connectionsAllowed) { //Check To See If All Expected Clients Have Connected
            allClientsConnected = true; //Set The Flag And Terminate The Loop
            std::cout << "All Clients Have Connected: Proceeding With RF Detect Setup " << std::endl;
        } //endIF - All Clients Connected Check

    } //endWhile - Wait For Client To Connect
} //End Of Function

void rfDetect::readData(lms_stream_t stream_id, bool firstCall) {
    //Read Buffer Representing One "Frame" From The LIME SDR Datastream
    if (firstCall) { //Set Proper Variable Size On The First Function Call Only -
        buffer_size = stream_id.fifoSize; //Get The Size Of The Buffer From The Stream Config
        buffer.resize(buffer_size); // Size The IQ Data Buffer - Note This Is Raw, Un-windowed Data
        rx_metadata.flushPartialPacket = false; //currently has no effect in RX
        rx_metadata.waitForTimestamp = false; //currently has no effect in RX
        std::cout << "Starting data reception..." << std::endl;
    } //endIF - First Function Call Check

    // Read IQ Data From The Lime SDR - Note: Buffer HAS To Be Of Float Type (Which Is Dumb), So Re-Cast This In Place
    samplesRead = LMS_RecvStream(&stream_id, buffer.data() , buffer_size, &rx_metadata, 50); //LMS Uses Floats For Its Buffer

    if (samplesRead > 0) { //This Indicates Successful Read
        if (firstCall) { //On The First Read, Compute The Window Coefficients
            rfUtil.initHann(samplesRead); //Compute The Window Coefficients, But Only On The First Iteration
        } //endIF -  First Call Check
        //-- Do The Following Stack For Every Iteration --
        deMean(); //De-Mean The Raw IQ Data Prior To Windowing / FFT To Reduce Noise and DC-Offset
        bufferDouble.assign(buffer.begin(), buffer.end()); //Copy The Floating Point Data To A Vector Of Doubles
        rfUtil.HannWindow(bufferDouble); //Apply Hanning Window To The IQ Data Before Any Processing Takes Place - Spectral Leakage
        return; //Successful Read Should Terminate The Function Call
    } //endIF - Read Sample Success Check

    else  { //If We Didn't Read Any Samples, Something Is Wrong (Improve DEError Handling In The Future)
            std::cerr << "Receive Failed With Code: " << samplesRead << std::endl;
    } //endElse - Return Failure Code
}

void rfDetect::deMean() {
    //De-Mean Raw IQ Data To Remove The DC Offset
    sum = 0.0; //Initialize Sum Container Variable / Reset

    for (const auto& val : bufferDouble) { //Iteratively Compute The Sum Of The Elements
        sum += val;
    }
    averageValue = sum / static_cast<double>(bufferDouble.size()); // Compute And Store The IQ Averaged Value
    for (auto& val : bufferDouble) { //Iteratively De-Mean The Raw IQ Data To Normalize / Remove The DC Offset
        val -= averageValue;
    }
}

void rfDetect::processPSDFrame(bool firstCall, float samplingFreq, float centerFreq) {
    //Process Raw IQ Data Into Power Spectral Density For Analysis - Frame By Frame
    //We Need To Be Passing By Reference Here To Avoid Copying These Large Vectors (It's Okay For Singular Values)
    //1) Compute The FFT On The Raw IQ Data That Has Been De-Meaned
    rfUtil.computeFFT(rfUtil.readWindowedIQ(), true, false); //Perform FFT Of IQ Data Through RF Utilities - Must Perform Before Computing PSD
    //2) Next, Compute The Corresponding Frequency Bins For The FFT Collection, And Down Sample Them
    rfUtil.computeFreqBins(samplingFreq, centerFreq, buffer.size());; //Get The Associated Frequency Bins For The FFT
    //3) Finally, Compute The PSD
    rfUtil.computePSD(rfUtil.readfftBuffer(),samplingFreq); //Compute The Power Spectral Density Of The FFT Buffer
    //rfUtil.downSampleData(512,2); //DownSample The PSD Data Based On Bin Size
    freqBins_= &rfUtil.readFrequencyBins(); //Point To The Frequency Bin Data Computed Within RF Utilities
    psdData_ = &rfUtil.readpsdBuffer(); //Point To The PSD Data Compute
    //4) Collect A Pseudo Representative TimeStamp For The Computed Frame
    auto timeStampClock = std::chrono::system_clock::now(); //Update The TimeStamp For The Data Collect

    if (monitorData) { //Transmit The Data Via TCP To The Clients
        //Note: We Need To Send The Frequency Bin Data Every Call For The Circumstances In Which We Perform Frequency Hopping On The Radio
        sendTCPData(1); //Send The FFT DownSample Bin Data To The Clients - Might Want To Do This On First Function Call Only For Efficiency
        sendTCPData(2); //Send The Calculated PSD Data DownSample To The Clients
    } //endIF-Monitor Data Flag Check
}

void rfDetect::runDetectionLoop(lms_stream_t stream_id, float samplingFreq, float centerFreq) {
    //Purpose Of This Function If The Main Running Loop For Detecting RF Signals Of Interest From The LimeSDR
    //This First Set Of Calls Sets The First Call Flag To True, Because There Are Some Internal Initialization Tasks That Must Take Place Only Once
    readData(stream_id,true); //Read IQ Data From The LimeSDR Datastream Buffer
    processPSDFrame(true,samplingFreq,centerFreq); //Compute The PSD From The IQ Data With Initialization Tasks
    processDetections(true); //Process The Initial Detection Algorithm Results For The First Frame

    while (true) { //Iteratively Run The PSD Calculation For The IQ Data Coming In From The LimeSDR
        readData(stream_id,false); //Read The Raw IQ Data Collected For The Lime SDR - Based On Tuning Inputs Provided By The User
        processPSDFrame(false,samplingFreq,centerFreq); //Process The PSD From The Raw IQ Data Collected From The LimeSDR
        processDetections(false); //Run The Detection Algorithm
        std::this_thread::sleep_for(std::chrono::milliseconds(20)); // 50 Hz
    };
}

void rfDetect::processDetections(bool firstCall) {
    //The Purpose Of This Function Is To Evaluate PSD Data, Calculated From The LimeSDR IQ Data, To Determine What Signals Are Of Interest,
    //And How Long They Are Persistent, To Ultimately Classify Them As Detections
    if (detectionMode.find("Simple") != std::string::npos) { //Check To See If We Are Running The Simple Detection Mode
        //Iterate Over The Most Recent PSD Data That Has Been DownSampled
        for (int i = 0; i < psdData_->size(); i++) { //Iterate Over Each PSD Value
            if ((*psdData_)[i] >= minDetectionThreshold + noiseFloor) { //Check To See If This Bin Value Meets The Minimum PSD Criteria
                auto iterator = std::find(detectedFrequencies.begin(), detectedFrequencies.end(), (*freqBins_)[i]); //Define The Element Iterator
                if (iterator != detectedFrequencies.end()) { //Check To See If This Frequency Has Already Been Tagged As A Point of Interest - If It Has
                    elementIndex = std::distance(detectedFrequencies.begin(),iterator); //Get The Index Of The Unique Frequency
                    numberOfHistoricalDetections[elementIndex]++; //Increment The Historical Detection Counter At The Appropriate Index
                    numberOfCurrentDetections[elementIndex]++; //Increment The Dynamic Detection Counter At The Appropriate Index
                } //endIF - Check To See If This Frequency Has Been Previously Pre-Detected
                else { //This Frequency Has Not Been Previously Detected, It Needs To Be Added To The Detection Tracker Vector
                    uniqueBinIndexes.push_back(i); //Store The Unique PSD Index To Pass To RF Track
                    detectedFrequencies.push_back((*freqBins_)[i]); //Store The Associated Frequency Of This Detection
                    numberOfHistoricalDetections.push_back(1); //Initialize The Historical Counter For This New Unique Frequency Detection As An Integer Of Value 1
                    numberOfCurrentDetections.push_back(1); //Initialize The Current Counter For This New Unique Frequency Detection As An Integer Of Value 1
                    numberOfPreviousDetections.push_back(0); //This Frequency Has Not Been Detected Before
                } //endElse - Update Frequency Tracker
            } //endIF - Detection Threshold Check Relative To Noise Floor
        } //EndForLoop - Iteration Over DownSampled PSD Data

        if (!firstCall) {//If Previous Frames Have Been Calculated, We Have To Prune Detections That Are Falling Off From The Current Detections
            for (int i=0; i < numberOfCurrentDetections.size(); i++) { //Cross Compare Each Detection Element To The Previous Frame To See If The Detection Counter Has Incremented
                if (numberOfCurrentDetections[i] - numberOfPreviousDetections[i] == 0) {//If There Was No Detection Delta From The Previous Iteration - De-increment The Counter
                    if (numberOfCurrentDetections[i] > 0) {//De-Increment The Detection Counter
                        numberOfCurrentDetections[i]--; //De-Increment The Count
                    } //endIF - Counter Is Greater Than Zero
                    else { //Counter Is Already At Zero, Do Not De-Increment Anymore
                        continue; //Current Detections Are Already At Zero For This Value
                    } //endElse - Counter Is Already At Zero
                } //endIF - No Detection Change From Previous Iteration
            } //end Forloop Iteration Over The Detection Counters (Indexes Correspond To Unique Frequencies)
            numberOfPreviousDetections = numberOfCurrentDetections; //Essentially Copy The Values For The Next Iteration
        } //endIf - Logical Check To Make Sure This Is Not The First Call Of The Function
        else { //This IS The First Call, So Back-Up The Data For The Next Iteration
            numberOfPreviousDetections = numberOfCurrentDetections; //Essentially Copy The Values
        }
    } //endIF - Detection Mode Check
    else { //We Need To Plugin New Detection Logic Here
        std::cerr << "Did Not Recognize The Detection Mode Provided: Check The Input File" << std::endl;
    }

    //Package The Detection Data That Way It Can Be BroadCasted (Either By TCP or UDP)
    detectionDataConcatenated.clear(); //Clear The Concatenated Vector or "Buffer" In This Case
    for (int i = 0; i < detectedFrequencies.size(); i++) { //Iterate Over The Number Of Detected Frequencies: Note: The Size Of All 3 Sub Vectors Being Concatenated Are Equal
        detectionDataConcatenated.push_back(detectedFrequencies[i]); //This Is The Unique Frequency Detected In Hz
        detectionDataConcatenated.push_back(rfUtil.findClosestBin(detectedFrequencies[i])); //This Is The PSD Bin Index Of The Unique Frequencies (Pass To RF Track For Speed)
        detectionDataConcatenated.push_back(numberOfHistoricalDetections[i]); //This Is The Total Historical Count Of Detections For The Associated Signal
        detectionDataConcatenated.push_back(numberOfCurrentDetections[i]); //This Is The Current Amount Of Detections - Increases For New Detects, Decreases To Zero For Fading Detections
    } //endForLoop - Buffer Concatenation

    if (monitorData) {//If We Have Monitor Data Toggled On, We Need To Send Detection Messages To The Client
        sendTCPData(3);//Package And Send The Detection Header First, Followed By Any Of The Detection Data
        } //endIF - Monitor Data Flag Check

    if (passToTrack) {//We Need To Publish Detection UDP Message - RF Track Is Monitoring
        sendUDPData(); //Publish Detection Data To UDP BroadCast
    } //endIF - Pass To RF Track Flag
}//end Of Function

void rfDetect::sendTCPData(int dataSource) {
    //Send Data Out Over Established TCP Socket Connections (Will Only Run If monitorData Has Been Toggled On In The Input File)
    //Automatically Attempts To RF Detect Data To All External Data Monitoring Clients

    switch (dataSource) {
        case (1): //This Corresponds To Sending Frequency Bin Values Over The TCP Connections
            sendDataPtr_ = freqBins_; //Set The Data Pointer To The Frequency Bin Data
            break;
        case(2): //This Corresponds To Sending PSD Values Over TCP Connections
            sendDataPtr_ = psdData_; //Set The Data Pointer To The PSD Data
            break;
        case(3): //This Corresponds To The RF Detect Data
            sendDataPtr_ = &detectionDataConcatenated; //Assign The Pointer To The Newly Concatenated Vector
            break;
    } //end-Switch Statement Over Broadcast Types

    //Build The Header For The Selected Data Content
    TCPheader.dataSize = static_cast<uint32_t>(sendDataPtr_->size() * sizeof(double)); //Should Be A Standard Vector Of Doubles - Regardless Of Case
    TCPheader.dataType = dataSource; // 1 = FreqBin, 2 = PSD, 3 = Detect
    TCPheader.timeStamp = static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count()); //Mili-Seconds Since Epoch
    //Note: The Time Stamp Calculated Above Is An Estimate Of When The Data Was Packeged And Sent, And Serves As A Pseudo Surrogate As The Collection Time History Since Timesteps Are Small

    // Convert Header Fields To Network Byte Order - This Will Ensure Cross Platform Consistency
    TCPheader.dataSize = htonl(TCPheader.dataSize); // Integer At Computers Native Byte Order -> Big Endian Network Byte Order
    TCPheader.dataType = htons(TCPheader.dataType);
    TCPheader.timeStamp = htonll(TCPheader.timeStamp); // This Is Not A Built In Utility: htonll Is Defined In ioUtilities

    // Send The Header And Associated Data To All Of The Connected Clients
    for (int i = 0; i < clientCounter; i++) {
        //Loop Over All The Clients
        ssize_t sentBytes = send(socketConnectionsTCP[i], &TCPheader, sizeof(TCPheader), 0); //Send The Header Data Itself
        if (sentBytes != sizeof(TCPheader)) { //Check To See If Header Was Successfully Sent To The Client
            std::cerr << "Error Sending Frequency Bin Header To Socket Connection Number: " << socketConnectionsTCP[i] << std::endl;
            return;
        } //endIF - Header Transmission Error Check

        //Now We Need To Send The Actual Data Content
        size_t totalBytes = sendDataPtr_->size() * sizeof(double); //Calculate The Size Of The Transmission
        const char* dataPtr = reinterpret_cast<const char*>(sendDataPtr_->data()); //Create A Pointer To The Data Of The Appropriate TypeCast
        size_t remainingBytes = totalBytes; //Set The Counter For Remaining Bytes That Have Yet To Be Send To The Client

        while (remainingBytes > 0) { //Iterate Over The Bytes Left To Be Sent To The Client
            ssize_t bytesSent = send(socketConnectionsTCP[i], dataPtr, remainingBytes, 0); //Send As Much Information As Possible
            if (bytesSent <= 0) { //Failed To Send Any Information - Probably Some Sort Of Disconnection
                std::cerr << "Error Sending Frequency Bin Data" << std::endl;
                return;
            }
            remainingBytes -= bytesSent; //Re-calculate The Amount Of Bytes That Need To Be Sent
            dataPtr += bytesSent; //Adjust The Data Pointer To Point To The Next Set Of Information
        } //end While - Iterating Over Remaining Bytes
    } //endForLoop Iterating Over Clients For Send Message
}//endOf Function

void rfDetect::sendUDPData() {
    //Publish Detection Data Via UDP On The Locally Specified Port (Config File) That Is Being Monitored By RF Track
    //DetectionDataConcatenated Is [Frequencies Detected ; Lifetime Total Detections ; Recent Detections] Concatenated Together

    ssize_t sent = sendto(udpConnections[0], detectionDataConcatenated.data(), detectionDataConcatenated.size() *sizeof(float), 0,
                          reinterpret_cast<sockaddr*>(&dest), sizeof(dest));
    if (sent < 0) {
        std::cout << "Warning: Failed To Publish Detection Data To UDP Port Specified By The User Input" << std::endl;
    }
    int c = 4;

}


