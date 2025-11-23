// rfTrack.cpp - Implementation
// Class Is Intended To Process Detections From RF Detect, And Use Heading Angles From The Flight Controller To Perform Direction Finding
// For The Signals Of Interest
// Written by Brandon Braswell
// Last Updated: 10/29/2025
#include <iostream>
#include "rfTrack.h"
#include <string>
#include <vector>
#include <cmath>
#include <chrono>
#include <thread>   // for std::this_thread::sleep_for
#include "LimeSuite.h"
#include <cstring>        // for memset
#include <arpa/inet.h>    // for sockaddr_in, inet_ntoa
#include <sys/socket.h>   // for socket, bind, recvfrom
#include <unistd.h>       // for close()
#include "../Utilities/ioUtilities.h"
#include "../rfUtilities/rfSimpleUtilities.h"

using namespace rfMath;
using namespace std::chrono;

// Parameterized constructor definition
rfTrack::rfTrack(std::string filePath):cube1("../inputFiles/cubeOrangeConfig.txt") { // Member initializer list - Initialize Cube Orange Also
    configFilePath = filePath; //Set The Private Variable For The Provided File Path
    rawVariableValues = readInputFile(configFilePath); //Parse The Raw Var / Val Pairs From The Config File
    setInputs(); //Populate The Member Variables From The Raw Inputs
} //End Of Constructor

// Destructor
rfTrack::~rfTrack() {
    //Remove Files And Tear Down Class Here

} //End Of Destructor

void rfTrack::setInputs () {
    //Read RF Detect Inputs From User Defined Input File
    useTelemetryStub = convertStrtoBool(rawVariableValues["useTelemetryStub"]); //Convert From String To Boolean
    std::tie(rfDetectIPAddr, rfDetectPort)  = parseConnectionInfo(rawVariableValues["rfDetectConnectionInfo"]); //Already A String
    detectionTimeout = std::stod(rawVariableValues["detectionTimeout"]); //Convert To Double Value
    initialSweepAngleThreshold = std::stod(rawVariableValues["initialSweepAngleThreshold"]); //Convert To Double Value
    sweepAngleThreshold = std::stod(rawVariableValues["sweepAngleThreshold"]); //Convert To Double Value
    expansionAngleIncrement = std::stod(rawVariableValues["expansionAngleIncrement"]); //Convert To Double Value
    //rateOfChangeThreshold = std::stod(rawVariableValues["rateOfChangeThreshold"]); //Convert To Double Value
    headingConvergenceThreshold = std::stod(rawVariableValues["headingConvergenceThreshold"]); //Convert To Double Value
    detectionPowerPSD = std::stod(rawVariableValues["detectionPowerPSD"]); //Convert To Double Value

    if (useTelemetryStub) {//Populate The Fake Bearing Angles For The Stub Implementation
        populateBearingAngles(); //0-360 Degrees Repeating
    }; //endIF - Telemetry Stub Flag Check

    //Setup Any Socket Connections Established In The Input File
    setupUDPSocket(rfDetectPort,"Attempting To Setup A UDP Socket For Reading Detections From RF Detect");
}

void rfTrack::populateBearingAngles() {
    //Populate Fake Bearing Angles For The Stub Implementation
    std::cout << "Stub Flag Set To True, Populating Mock Bearing Angles For Development" << std::endl;
    int angleNumber = 1000; //Arbitrary Number Of Angles
    double resolution = 5.0; //Arbitrary Delta Between Bearing Angles
    stubBearingAngles.resize(angleNumber); //Arbitrarily Create A Large Vector Of Angles
    for (int i = 0; i < angleNumber; i++) { //Create Circular Angles In X Increments
        stubBearingAngles[i] = wrapDegrees(i * resolution);
    }
}

void rfTrack::deMean() {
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

void rfTrack::setupUDPSocket(const int& portNumber, const std::string& connectionMessage) {
    //Purpose Of This Function Is To Start A UDP Socket Connection (ClientSide) To RF Detect (Server Side)
    //RF Detect Will Continuously Send UDP Messages Containing Any RF Detections, And RF Track Will Task Based On Those
    std::cout << connectionMessage << std::endl;

    //Attempt To Create The Socket Connection
    socketID = socket(AF_INET, SOCK_DGRAM, 0); //AF_NET = IPv4 Addresses, SOCK_DGRAM = UDP Protocol, 0 = Default Protocol Of UDP
    if (socketID < 0) { //Failed To Create The Socket Connection
        std::cout << "Failed To Create The Socket Connection" << std::endl;
    } //endIF - Failure To Create Socket Connection Check

    //Define For Local Addresses Only
    recvAddr.sin_family = AF_INET; //IPv4 Protocol
    recvAddr.sin_addr.s_addr = INADDR_ANY; //IPv4 Protocol
    recvAddr.sin_port = htons(portNumber);  //Port To Listen On

    if (bind(socketID, (sockaddr*)&recvAddr, sizeof(recvAddr)) < 0) {
        std::cout << "Error: Could Not Bind Socket To Provided Port" << std::endl;
        close(socketID);
    } //endIF - Socket Connection Failure

    else { //Socket Was Opened Successfully
        std::cout << "Success: UDP Listener Is Active On Port: " << portNumber << std::endl;
    } //endElse - Socket Setup Success
}

void rfTrack::readDetectionData() {
    //Read The Detection Data Being Published To The Local Port Via UDP
    senderLen = sizeof(senderAddr);
    bytesReceived = recvfrom(socketID, rawDetectDataBuffer, sizeof(rawDetectDataBuffer) - 1, 0,
                                     reinterpret_cast<sockaddr*>(&senderAddr),
                                     &senderLen);

    //Translate The Raw Data Back Into A Floating Point Vector
    if (bytesReceived > 0) { //Repopopulate The Decypoecpyhered Message Buffer
        numFloats = bytesReceived / sizeof(float);
        rfDetectData.clear(); //Clear The Buffer - Clean This Up To First Call Flag Once Working
        rfDetectData.resize(numFloats); //data.clear(); <- Need T
        std::memcpy(rfDetectData.data(), rawDetectDataBuffer, bytesReceived);
        int c = 4;
    }
}

void rfTrack::readIQData(lms_stream_t stream_id, bool firstCall) {
    //Read Buffer Representing One "Frame" From The LIME SDR Datastream
    //Read Buffer Representing One "Frame" From The LIME SDR Datastream
    if (firstCall) { //Set Proper Variable Size On The First Function Call Only -
        buffer_size = stream_id.fifoSize; //Get The Size Of The Buffer From The Stream Config
        buffer.resize(buffer_size); // Size The IQ Data Buffer - Note This Is Raw, Un-windowed Data
        rx_metadata.flushPartialPacket = false; //currently has no effect in RX
        rx_metadata.waitForTimestamp = false; //currently has no effect in RX
        bufferDouble.resize(buffer_size);
        std::cout << "Starting data reception..." << std::endl;
    } //endIF - First Function Call Check

    // Read IQ Data From The Lime SDR - Note: Buffer HAS To Be Of Float Type (Which Is Dumb), So Re-Cast This In Place
    samplesRead = LMS_RecvStream(&stream_id, buffer.data() , buffer_size, &rx_metadata, 50);

    if (samplesRead > 0) { //This Indicates Successful Read
        if (firstCall) {
            rfUtil.initHann(samplesRead);
        }
        std::copy(buffer.begin(), buffer.begin() + samplesRead, bufferDouble.begin());
        deMean(); //De-Mean The Raw IQ Data Prior To WInd
        rfUtil.HannWindow(bufferDouble); //Apply Hann Filter To The IQ Data Before Any Processing Takes Place - This Is What We Should Be Using Moving Forward
        return; //Successful Read Should Terminate The Function Call
    } //endIF - Read Sample Success Check

    else if (samplesRead == 0) { //If We Didnt Read Any Samples, Something Is Wrong (Improve DEError Handling In The Future)
        std::cerr << "Receive failed with code: " << samplesRead << std::endl;
    } //endElse - Return Failure Code
}

void rfTrack::processPSDFrame(bool firstCall, float samplingFreq, float centerFreq, int binIndex) {
    //Process Raw IQ Data Into Power Spectral Density For Analysis - Frame By Frame
    //We Need To Be Passing By Reference Here To Avoid Copying These Large Vectors (It's Okay For Singular Values)

    //1) Compute The FFT On The Raw IQ Data That Has Been De-Meaned
    rfUtil.computeFFT(rfUtil.readWindowedIQ(), firstCall, false); //Perform FFT Of IQ Data Through RF Utilities - Must Perform Before Computing PSD

    //2) Next, Compute The Corresponding Frequency Bins For The FFT Collection, And Down Sample Them
    //if (firstCall){
        //rfUtil.computeFreqBins(samplingFreq, centerFreq, buffer.size());; //Get The Associated Frequency Bins For The FFT
        //rfUtil.downSampleData(512,1); //DownSample The Freq Bin Data
        //DownSampledBinData_= &rfUtil.readDownSampledFreqBinData(); //Read The Down Sampled Frequency Bin Data
    //}

    //rfUtil.downSampleData(512,1); //DownSample The Freq Bin Data Based On Bin Size
    //3) Finally, Compute The PSD Value For The Desired Frequency
    rfUtil.computeWindowedPSD(rfUtil.readfftBuffer(),samplingFreq,binIndex); //Compute The Power Spectral Density Of The FFT Buffer
    //rfUtil.downSampleData(512,2); //DownSample The PSD Data Based On Bin Size

    //DownSampledPSDData_ = &rfUtil.readpsdBuffer(); //&rfUtil.readDownSampledPSDData(); //Read The Down Sampled PSD Data

    //4) Collect A Pseudo Representative TimeStamp For The Computed Frame
    auto timeStampClock = std::chrono::system_clock::now(); //Update The TimeStamp For The Data Collect
}


double rfTrack::getAngle(int iterationIndex) {
    //The Purpose Of This Function Will Eventually Be To Query The Heading Angle From The Flight Dynamics Service
    //For Now, Just Return The Stub Angles
    if (useTelemetryStub) {
        return stubBearingAngles[iterationIndex];
        }
    else { //Note, iterationIndex Isnt Used If We Are Not Using The Stub
        return cube1.getHeadingAngle(); //Read And Return The Heading Angle From The Cube Orange
    }
}


void rfTrack::runInitialTrackingLoop(lms_stream_t stream_id, float samplingFreq, float centerFreq) {
    //Initial CallStack For The First Bearing Angle Estimation (Plane Will Rotate Full 360 Degrees)
    //RF Detect - Which Will Communicate Over A UDP Connection
    std::cout << "Starting Initial Detection, Expecting A Sweep Of 360 Degrees" << std::endl;
    initialDetectionFlag = false; //Indicates We Have Not Yet Received Any Detection Information From RF Detect
    initialBearingFlag = false; //Indicates We Have Not Yet Performed The Initial Bearing Angle Estimation

    auto duration = std::chrono::duration<double>(detectionTimeout); //Set The Timeout Value Outside Of Any Loop

    while (!initialDetectionFlag){ //Attempt To Continuously Get Detection Data From RF Detect
        readDetectionData(); //See If Any New Detection Messages Have Been Published

        if (rfDetectData.size() > 0) {//If We Have At-Least One Detected Frequency - Right Now This Only Works For One Target
            iterationCounter = 0; //Initialize The Iteration Counter
            initialDetectionFlag = true; //Indicate That We Have Received Detection Data - Will Break Outer Loop
            while (!initialBearingFlag) {//Expect The Aircraft Will Circle In A Hover Until We Discover The Peak Signal
                if (iterationCounter < 1) {//First Call = True On The Very First Iteration To Set Up Member Variables From RF Utilities
                    readIQData(stream_id, true); //Collect IQ Data With The LimeSDR Corresponding To The Directional Antenna - First Call
                    processPSDFrame(true, samplingFreq, centerFreq, rfDetectData[1]); //Process The PSD Frame - First Call
                    HeadingAngleOld = getAngle(iterationCounter); //Note Iteration Counter Does Nothing If We Are Not On The Stub
                    sweepAngleBuffer.push_back(HeadingAngleOld); //Store The Associate Aircraft Heading Angle
                    sweepPSDBuffer.push_back(rfUtil.readpsdValue()); //Push Back The First PSD Value On The Specified Detection Bin
                    iterationCounter++; //Increment The Iteration Counter
                } //endIF - First Call Check

                readIQData(stream_id, false); //Collect IQ Data With The LimeSDR Corresponding To The Directional Antenna - First Call
                processPSDFrame(false, samplingFreq, centerFreq, rfDetectData[1]); //Process The PSD Frame - First Call
                HeadingAngleCurrent = getAngle(iterationCounter); //Get The Current Heading Angle
                //std::cout << "Heading Angle Print: " << HeadingAngleOld << std::endl;
                deltaAngle = angleDiffDeg(HeadingAngleCurrent, HeadingAngleOld);
                totalRotation += deltaAngle; //Update The Total Rotation Counter
                if ( deltaAngle > 0) {//We Are Turning In A Clockwise Direction
                    std::cout << "Turning: " << std::endl;
                    sweepAngleBuffer.push_back(HeadingAngleCurrent); //Pull From Stub
                    sweepPSDBuffer.push_back(rfUtil.readpsdValue()); //Push Back The First PSD Value On The Specified Detection Bin
                    iterationCounter++; //Increment The Iteration Counter
                    HeadingAngleOld = HeadingAngleCurrent; //Overwrite The Old Angle
                    std::cout <<"Logging Angle Measurement For: " << HeadingAngleCurrent << " Degrees" << std::endl;
                } //endIF - Check For C
                else {
                    std::cout << "Not Turning" << std::endl;
                    HeadingAngleOld = HeadingAngleCurrent; //Overwrite The Old Angle
                    std::cout <<"Antenna Is Not Sweeping In A Clockwise Direction, Ignore Measurement" << std::endl;
                }

                if (totalRotation >= initialSweepAngleThreshold) { //Determine If Aircraft Heading Has Completed A Full Circle
                    auto iterator = std::max_element(sweepPSDBuffer.begin(), sweepPSDBuffer.end()); //Find The Index Of The Maximum Measured Signal
                    angularIndex = std::distance(sweepPSDBuffer.begin(), iterator); //Get The Index For The Associate Bearing Angle
                    initialBearingFlag = true; //Set The Bearing Flag To True To Break The While Loop
                    convergedHeading = sweepAngleBuffer[angularIndex];
                    std::cout << "Bearing Angle For " << rfDetectData[0] << " MHz Signal Determined To Be " << convergedHeading << " Degrees (Absolute NED)" << std::endl;
                    sweepAngleBuffer.clear();
                    sweepPSDBuffer.clear();
                } //endIF - 360 Sweep Complete Check
            } //endWhile - 360 Degree Sweep Not Completed
        } //endIf - Detection Data Present Check
        else { //We Havent Received Detection Data
            std::cout << "No Detection Data Received, Retrying In " << detectionTimeout << " Seconds" << std::endl;
            std::this_thread::sleep_for(duration); //Pause - Based On User Defined Value - And Then Re-read Detection Messages
        }
    } //endWhile - No Detection Data Received

    //Here Is Where We Would Add Logic To Command The Airplane To This Heading Angle

    //Now, We Need To Enter The Continous Tracking Loop
} //endMethod

void rfTrack::runContinuousTrackingLoop(lms_stream_t stream_id, float samplingFreq, float centerFreq) {
    //Continuous Tracking Algorithm (Heading Sweeps) - Needs To Be Updated For Active Commanding

    //First, Determine If The Aircraft Heading Angle Is Within Some Tolerance - In Final Implementation, We Should Be
    //Commanding This Heading Change And Verifying Prior To Entering This Method
    initialHeadingAchieved = false; //Initialize This As False
    auto waitDuration = std::chrono::duration<double>(0.25); //Keep This A Small Number For Now, The Airplane Turns Fast

    while (!initialHeadingAchieved) {//We Need To Make Sure We Are Aligned Before Moving On
        HeadingAngleCurrent = getAngle(iterationCounter); // read latest heading
        std::cout << "Current Heading Angle: " << HeadingAngleCurrent << std::endl;
        headingError = angleDiffDeg(HeadingAngleCurrent, convergedHeading); //Compute The Current Heading Error (Absolute)
        std::cout << "Heading Angle Debug: " << HeadingAngleCurrent << std::endl;
        if (std::abs(headingError) <= headingConvergenceThreshold) { //Check To See If This Is Within Tolerance
            initialHeadingAchieved = true; //Set The Condition To Break The While Loop
            HeadingAngleOld = HeadingAngleCurrent; //Update The N-1 Measurement
            std::cout << "Heading Has Converged Within +/- " << headingConvergenceThreshold << "Degrees of Target " << convergedHeading << " Degrees" << std::endl;
        } //endIF - Aircraft Is Within Tolerance Of The Initial Heading
        else { //Aircraft Has Not Converged On The Initially Commanded Heading
            std::cout << "Aircraft Heading Is Out Of Tolerance With The Commanded Angle:  " << headingError << "Degrees, Waiting To Recheck" << std::endl;
            std::this_thread::sleep_for(waitDuration);
        }  //endElse - Aircraft Has Not Converged On Initially Determined Heading
    } //endWhile - Converged Heading Check Gate

    //Start Continuous Tracking Sweep Once Heading Angle Has Been Achieved (Within Tolerance)
    while (true) {
        iterationCounter = 0; //Reset The Iteration Counter
        totalRotation = 0; //Set The Total Rotation Tracker Back To Zero
        leftSweepBound  = wrapDegrees(HeadingAngleCurrent - sweepAngleThreshold); //Calculate The LeftMost Angular Bounds Of The Sweep - User Defined
        rightSweepBound = wrapDegrees(HeadingAngleCurrent + sweepAngleThreshold); //Calculate The RightMost Angular Bounds Of The Sweep - User Defined
        halfSweepAchieved = false; //Logical Flag For The Half-Sweep
        wholeSweepAchieved = false; //Logical Flag For The Whole-Sweep
        sweepAngleBuffer.clear(); //Clear Out But Re-Use The Buffers From The Sweep Above
        sweepPSDBuffer.clear(); //Same As Above

        SweepAngleStart = getAngle(iterationCounter);; //Record The Angle We Start The Sweep With

        while (!halfSweepAchieved) { //First Perform A Half-Sweep In The Clockwise Direction
            HeadingAngleCurrent = getAngle(iterationCounter); //Update The Angular Measurement From The Flight Controller
            deltaAngle = angleDiffDeg(HeadingAngleCurrent, HeadingAngleOld); //Compute The Relative Difference Between Angles For This Frame

            if (deltaAngle > 0) { //Only Record A Measurement If We Are Turning Clockwise
                readIQData(stream_id, false); //Raw IQ From Directional LimeSDR
                processPSDFrame(false, samplingFreq, centerFreq, rfDetectData[1]); //Get The PSD Number
                sweepAngleBuffer.push_back(HeadingAngleCurrent); //Store The Current Angle In The Buffer
                sweepPSDBuffer.push_back(rfUtil.readpsdValue()); //Store The Current PSD Value In The Buffer
                HeadingAngleOld = HeadingAngleCurrent; //Update The N-1 Angle For The Next Iteration
            } //endIF - Clockwise Rotation Check

            // Check To See If We Have Completed The Sweep
            totalRotation = angleDiffDeg(HeadingAngleCurrent, SweepAngleStart); //Check To See If We Have Completed The Sweep
            if (std::abs(totalRotation) >= sweepAngleThreshold) {
                halfSweepAchieved = true; //Set The Condition To Break Inner While Sweep Loop
            } //endIF - Check To See If Sweep Has Been Completed
            iterationCounter++; //Increment The Iteration Counter (Used For Debugging)
        } //endWhile - First Half-Sweep Sub-Algorithm

        // Evaluate The First Half Sweep For Target Detection Criteria
        auto iter= std::max_element(sweepPSDBuffer.begin(), sweepPSDBuffer.end()); //Find The Max PSD Value -Iterator
        maxValue = *iter; //OverWrite The Max PSD Value

        if (maxValue >= detectionPowerPSD) { //Target Detection Threshold
            angularIndex = std::distance(sweepPSDBuffer.begin(), iter); //Get The Corresponding Heading Angle Index Of The Maximum Value
            std::cout << "Updated Target Bearing Angle: " << sweepAngleBuffer[angularIndex] << " Degrees " << std::endl;
            continue; //Continue The Outer Infinite While Loop Iteration
        } //endIF - Target Detection Check On The Half-Sweep

        //If This Segment Runs, We Did Not Meet The Detection Criteria And Need To Complete A Full Right To le
        deltaAngle = 0; //Reset The Change In Angle
        sweepAngleBuffer.clear();
        sweepPSDBuffer.clear();
        SweepAngleStart = HeadingAngleCurrent; //We Are Now Starting The Sweep From The Right Most Angular Bound
        HeadingAngleOld   = HeadingAngleCurrent; //Update The N-1 Angle Tracker


        while (!wholeSweepAchieved) { //Now We Must Turn Counter-Clockwise And Complete And Entire Right To Left Sweep
            HeadingAngleCurrent = getAngle(iterationCounter); //Update The Heading Angle Measurement
            deltaAngle = angleDiffDeg(HeadingAngleCurrent, HeadingAngleOld); //Re-Compute The Change In Angle For The Frame

            if (deltaAngle < 0) { //Check To Make Sure That We Are Rotating Counter Clock-Wise
                readIQData(stream_id, false); //Collect IQ Measurements From The Directional LimeSDR
                processPSDFrame(false, samplingFreq, centerFreq, rfDetectData[1]); //Compute PSD
                sweepAngleBuffer.push_back(HeadingAngleCurrent); //Store The Heading Angle
                sweepPSDBuffer.push_back(rfUtil.readpsdValue()); //Store The PSD Value
                HeadingAngleOld = HeadingAngleCurrent; //Update The N-1 Heading Angle For The Next Iteration
            } //endIF - We Are Turning Counter Clockwise

            totalRotation += deltaAngle; //Update The Total Rotation Of The Airplane
            if (std::abs(totalRotation) >= (2 * sweepAngleThreshold)) { //Check To See If We Have Swept The Alloted Amount
                wholeSweepAchieved = true;
            } //endIF - Whole Sweep Angle Rotation Check

            iterationCounter++; //Update The Iteration Counter For Debugging Purposes
        } //endWhile - Whole Sweep Sub Loop (Right To Left Counter Clockwise)

        //Now, Evaluate The Full Sweep To See If We Have Exceeded The Target Detection Threshold
        //If We Haven't, We Must Increase The Search Bounds
        iter= std::max_element(sweepPSDBuffer.begin(), sweepPSDBuffer.end()); //Find The Max PSD Value -Iterator
        maxValue = *iter; //OverWrite The Max PSD Value

        if (maxValue >= detectionPowerPSD) { //Target Detection Threshold
            angularIndex = std::distance(sweepPSDBuffer.begin(), iter); //Get The Corresponding Heading Angle Index Of The Maximum Value
            std::cout << "Updated Target Bearing Angle: " << sweepAngleBuffer[angularIndex] << " Degrees " << std::endl;
            continue; //Continue The Outer Infinite While Loop Iteration
        } //endIF - Target Detection Check On The Full Sweep

        //If We Have Failed To Accomplish A Detection On The Full Sweep, We Must Increase The Search Bounds By The User Alloted Amount From The Input File
        sweepAngleThreshold += expansionAngleIncrement; // expand search region
        std::cout << "No Detection, Expanding Sweep To +/- " << sweepAngleThreshold << " Degrees" << std::endl;

    } //end Infinite While Loop
}
