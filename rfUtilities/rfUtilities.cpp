// rfUtilities.cpp - Definition
// Contains various rf functions and mathematical utilities to facilitate computation and processing of complex data
// Modified To Be Converted Into A Class - For Persistent Memory and Function Calls (Mostly FFT + PSD Applications)
// Simple Functions Have Been Stripped Out Into rfMath Namespace
// Written by Brandon Braswell
// Last Updated: 10/21/2025

#include <iostream>
#include <iomanip>
#include <vector>
#include <complex>
#include <cmath>
#include <numbers>
#include "rfUtilities.h"
#include <numeric>

#include "rfSimpleUtilities.h"
#include "fftw3.h" //Fastest Fourier Transform In The West

using namespace rfMath;

//Class Constructor
rfUtilities::rfUtilities() {
} //End Of Constructor

//Class Destructor
rfUtilities::~rfUtilities() {
    //Remove Files And Tear Down Class Here

} //End Of Destructor


void rfUtilities::initHann(size_t size) {
    hannCoeffs.resize(size);
    const double factor = 2.0 * std::numbers::pi / (size - 1);
    for (size_t i = 0; i < size; ++i)
        hannCoeffs[i] = 0.5 * (1.0 - std::cos(factor * i));
}

void rfUtilities::HannWindow(const std::vector<std::complex<double>>& iqData) {
    //Apply Hanning Window To Raw IQ FFT Data To Reduce Spectral Leakage - Dramatically Reduces The Sidelobes Of The Received Signal
    //In Other Words, It Makes The Signal Power Appear Sharper By Reducing Sidelobes In The Data
    iqDataWindowed.clear();//Clear The Budffer
    iqDataWindowed.resize(iqData.size()); //Re-Size The Windowed Buffer Vector
    for (int i = 0; i < iqData.size(); i++) { //Iterate Over Each Element
        iqDataWindowed[i] = iqData[i] * hannCoeffs[i];
    } //endForLoop Iterating Over Input Data
}

void rfUtilities::computeFreqBins(double samplingFreq, double centerFreq, double fftSize) {
    //The Purpose Of This Function Is To Return A Vector Of Adjusted Frequencies That Accompany An FFT IQ Output
    //Units Of An Individual Element is Hz
    frequencyBins.resize(fftSize); //Correctly Size The Output
    freqResolution = samplingFreq/fftSize; //Get The Individual Bin Frequency Resolution
    startingFreq = centerFreq - (samplingFreq/2.0);

    for (int i = 0; i < fftSize; ++i) {
        frequencyBins[i] = startingFreq + i * freqResolution;
    }
    return; //End Method - This Has Now Populated The Member Variable For The Frequency Binds
}

void rfUtilities::computeFFT(std::vector<std::complex<double>>& iqData, bool firstCall, bool lastCall) {
    //Wrapper Function For Ease Of Use For Calling FFTs Using FFTW Library (Floating Double Precision Implementation)
    if (firstCall) { //On First Implementation (Single Call Or First Iteration Of Loop, Do The Following:
        fftBuffer.resize(iqData.size()); //Resize Class Private Member Variable Based On The Size Of The Provided Input
        inData = reinterpret_cast<fftw_complex*>(iqData.data()); //Treat These Blocks Of Memory As The Type That FFTW3 Understands - Will Not Work On Variables Tagged As Constant
        outData = reinterpret_cast<fftw_complex*>(fftBuffer.data()); //But Keep Them Complex Arrays
        //On The First Call, Make Sure We Spend The Investment To Let FFTW Search Its Internal Algorithms To Identify The Best Plan For Execution
        //This Takes A Long Time On The Initial Call, But Once Complete, We Will Recycle This Plan i
        fftPlan  = fftw_plan_dft_1d(iqData.size(), inData, outData, FFTW_FORWARD, FFTW_ESTIMATE); //Set  Up The FFT - Should Probably Change This To Measure Once Not Debbugging
        //Note: Use Patient Call To Get Almost The Best Algorithm Performance As Possible Since We Will Be Looping These A Lot
    } //endIF - First Call Initilization Check
    else { //Plan Has Already Been Set-Up, But Lets Clean Up The Buffers
        fftBuffer.assign(iqData.size(), {0.0, 0.0}); // Clear Output Buffer
    } //endElse - Not First Call, Clean Buffer Values

    fftw_execute_dft(fftPlan, reinterpret_cast<fftw_complex*>(iqData.data()),reinterpret_cast<fftw_complex*>(fftBuffer.data()));
    //Execute The FFT Plan - Negative Frequencies Are On The Right, Positive Are On The Left, And DC Offset Is On The Left, So Rotate And Shift The FFT
    std::rotate(fftBuffer.begin(), fftBuffer.begin() + fftBuffer.size()/2, fftBuffer.end()); //Shift The FFT To Align DC Offset To The Center

    if (lastCall) { //Destroy The Plan And Free Up Memory
        fftw_destroy_plan(fftPlan);
        }
}

void rfUtilities::computePSD(const std::vector<std::complex<double>>& fftData, float samplingFrequency) {
    psdBuffer.resize(fftData.size(),0.0); //Size The Output Array Based On The Provided Data (FFT Data Is 2 Columns So Dont Use That)
    psdDenom = (samplingFrequency  * hannRMS * fftData.size());

    for (int i = 0; i < fftData.size(); ++i) { //Iterate Over The IQ Inputs And Store The PSD Calculation In The Output
        gainLinear = computeLinGain(fftData[i]); //First Compute The Linearized Gain
        psdValue = (gainLinear *gainLinear ) / psdDenom;
        psdBuffer[i] = 10.0 * fast_log10f(psdValue); //dB per Hz - Add Very Small Offset To Avoid Potential Log 0 Condition
    }
    //Shift The PSD Such That The DC Offset Component Is Moved To The Center Frequency
    //std::rotate(psdBuffer.begin(), psdBuffer.begin() + psdBuffer.size()/2, psdBuffer.end());
}

void rfUtilities::computeWindowedPSD(const std::vector<std::complex<double>>& fftData, float samplingFrequency, int indexOfInterest) {
    windowedPSDBuffer.clear();
    windowPSDBuffer.clear();
    psdDenom = (samplingFrequency  * hannRMS * fftData.size());
    lowerBound = indexOfInterest - 1;
    upperBound = indexOfInterest + 1;

    for (int j = 1; j <10; j++) { //Iterate For Multiple Measurements
        for (int i = lowerBound ; i < upperBound; i++) { //Within One Measurement, Check Neighboring Bins
            gainLinear = computeLinGain(fftData[i]); //First Compute The Linearized Gain
            windowPSDBuffer.push_back(10.0 * fast_log10f((gainLinear * gainLinear ) / psdDenom));
        }
        windowedPSDBuffer.push_back(*std::max_element(windowPSDBuffer.begin(), windowPSDBuffer.end()));; //Store This Iteration
        windowPSDBuffer.clear();
    }
    singularPSD = *std::max_element(windowedPSDBuffer.begin(), windowedPSDBuffer.end());
}

int rfUtilities::findClosestBin(float targetFrequency){
    //Purpose Of This Function Is To Find The Closest Bin In The DownSampled Frequency Bin Data To The Target Value

    size_t closestIndex = 0;
    double smallestDiff = std::abs(frequencyBins[0] - targetFrequency);
    double diff;

    for (size_t i = 1; i < frequencyBins.size(); ++i) {
        diff = std::abs(frequencyBins[i] - targetFrequency);
        if (diff < smallestDiff) {
            smallestDiff = diff;
            closestIndex = i;
        }
    }
    return closestIndex;
}

void rfUtilities::downSampleData(int binSize, int dataType) {
    //The Purpose Of This Function Is To DownSample Data Prior To Sending It To The Client
    //This Will Improve Messaging Times, and Reduce Computational Burden On The Client Side

    if (dataType == 1) { //Frequency Bin Data
        //DownSample The Frequency Bin Data By Averaging The Values Within Each Bin
        binNumber = std::ceil(frequencyBins.size() / binSize); //Always Round Up Such That We Grab Any Remainder
        downSampledFreqBinData.assign(binNumber, 0.0); //Size The Container Vector For The Output

        for (int i = 0; i < binNumber; ++i) { //Iterate Over The Number Of Samples
            startIndex = i * binSize; //Left Most Index For The Window
            stopIndex = std::min(startIndex + binSize,static_cast<int>(frequencyBins.size())); //Right Most Index For The Window
            avgValue = std::accumulate(frequencyBins.begin()+startIndex,frequencyBins.begin()+stopIndex,0.0)/static_cast<double>(binSize); //Compute The Average Inside The Bin
            downSampledFreqBinData[i] = avgValue; //Store The Average Value
        } //endForLoop - Iterating Over Bin Number
    } //endIF - Frequency Bin Data Check

    else {//This Is PSD Data, In Which Case We Must Return The Maximum Value Inside Each Frequency Bin
        binNumber = std::ceil(psdBuffer.size() / binSize); //Always Round Up Such That We Grab Any Remainder
        downSampledPSDBinData.assign(binNumber, 0.0); //Size The Container Vector For The Output
        for (int i = 0; i < binNumber; ++i) { //Iterate Over The Number Of Samples
            startIndex = i * binSize; //Left Most Index For The Window
            stopIndex = std::min(startIndex + binSize,static_cast<int>(psdBuffer.size())); //Right Most Index For The Window
            maxValue = *std::max_element((psdBuffer.begin()+startIndex),psdBuffer.begin()+stopIndex); //Grab The Maximum Value Within The Bin
            downSampledPSDBinData[i] = maxValue;
            } //endForLoop - Iterating Over Bin Number
        } //endElse - PSD Data Conditional Check
    }
