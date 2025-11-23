// rfUtilities.cpp - Declaration
// Contains various rf functions and mathematical utilities to facilitate computation and processing of complex data
// Modified To Be Converted Into A Class - For Persistent Memory and Function Calls (Mostly FFT)
// Written by Brandon Braswell
// Last Updated: 10/20/2025

#ifndef rfUtilities_H
#define rfUtilities_H

#include <iostream>
#include <complex>
#include <cmath>
#include <vector>
#include <fftw3.h> //Fastest Fourier Transform In The West

class rfUtilities {
//Public Function Declarations
public:
    // Constructor
    explicit rfUtilities(); //Constructor declaration

    // Destructor
    ~rfUtilities(); // Destructor declaration

    //Public Methods
    //Getter Functions
    std::vector<std::complex<double>>& readWindowedIQ()  {return iqDataWindowed;} //Read IQ Data Post Processed Through Hann Window
    const std::vector<double>& readDownSampledFreqBinData() const {return downSampledFreqBinData;} //Return DownSampled Freq Bin Data To Pass To Client Connection
    const std::vector<double>& readDownSampledPSDData() const {return downSampledPSDBinData;} //Return DownSampled PSD Data To Pass To Client Connection
    const std::vector<double>& readFrequencyBins() const {return frequencyBins;}
    const std::vector<std::complex<double>>& readfftBuffer() const {return fftBuffer;} //Return Read Only Reference To FFT Data Buffer
    const std::vector<double>& readpsdBuffer() const {return psdBuffer;} //Return Read Only Reference To Calculated PSD Data Buffer
    const double& readpsdValue() const {return singularPSD;} //Return Read Only Reference To Calculated PSD Data Buffer

    //Operational Trigger Methods
    void computeFFT(std::vector<std::complex<double>>& input, bool firstCall, bool lastCall); //Easy Wrapper For Fast Fourier Transform
    void computePSD(const std::vector<std::complex<double>>& fftData, float samplingFrequency); //Compute PSD From Last FFT Buffer
    void computeWindowedPSD(const std::vector<std::complex<double>>& fftData, float samplingFrequency, int indexOfInterest); //Compute PSD At Targeted Index
    void computeFreqBins(double samplingFreq, double centerFreq, double sampleNumber); //Get Frequency Bin Vector Based On Sampling Parameters
    void HannWindow(const std::vector<std::complex<double>>& iqData); //Window To Reduce Spectral Leakage Of The IQ Data Measured By The SDR
    void downSampleData(int binSize, int dataType); //DownSample Data Prior To Sending It To A Client Via TCP
    int findClosestBin(float targetFrequency); //Returns The Closest Frequency Bin Index In The DownSampled Data To The Target Frequency
    void initHann(size_t size); //Initialize Hann Window Coefficients

private:
    //Variables
    int midPoint; //Index Corresponding To Center Frequency
    int deltaIdx; //Represents Indexical Distance From The Center Freq: Used For Quick Iteration To Build The Frequency Bin Output
    int binNumber; //The Number Of Bins Calculated From The Size Of The Input Vector (I.e. PSD Data) / The Requested NumBer O
    int startIndex; //Indexing Variable Used For Slicing In Data DownSampling - Lower Index Bound
    int stopIndex; //Indexing Variable Used For Slicing In Data DownSampling - Upper Index Bound
    int lowerBound; //Index Lower Bound For Windowed PSD
    int upperBound; //Index Of Upper Bound For Windowed PSD


    double gainLinear; //Temporary Variable For Linear Gain Used In The PSD Calculation
    double freqResolution; //Resolution Of Frequency Bin (Multiply By K To Get Specific Bin's Frequency Value)
    double startingFreq; //Starting Frequency For Creating PSD / FFT Frequency Bins
    double scaleFactor; //Used For Normalization Of The FFT Using FFTW3 - fftw_plan_dft_1d
    double psdValue; //Intermediary Variable For PSD Calculation (To Provide More Coherent Code)
    double maxValue; //Intermediate Variable For Storing The Maximum Value In An Array Slice For Data DownSampling
    double avgValue; //Intermediate Variable For Storing The Average(Mean) Value In An Array Slice For Data Downsampling
    double singularPSD; //Holds Value Of 1 PSD Calculation
    double psdDenom; //Denominator of PSD Function For Faster Computation
    const double hannRMS = std::sqrt(3.0 / 8.0); //Adjust Based On The RMS Value Power Loss Induced By The Hann Window

    static constexpr double invLog10 = 0.4342944819032518;

    // Fast approximate log10 for positive floats
    inline float fast_log10f(float x) {
        int exp;
        // Split x into mantissa and exponent: x = mant * 2^exp
        float mant = std::frexp(x, &exp);

        // Approximate log2(mant) using a cubic polynomial
        float log2mant = ((-0.34484843f * mant + 2.02466578f) * mant - 0.67487759f);

        // Convert base-2 log to base-10
        return (log2mant + exp) * 0.30102999566f; // (1 / log2(10))
    };


    std::vector<double> frequencyBins; //Frequency Bins Corresponding To The FFT/PSD Calculation Output Buffer (Same For Both)
    std::vector<double> psdBuffer; //Populated With Post Processed IQ Data From FFT Output Buffer (RF Math)
    std::vector<double> downSampledFreqBinData; //Vector To House DownSampled Frequency Bin Data
    std::vector<double> downSampledPSDBinData; //Vector To House General Purpose Down Sampled Data (Such As PSD Data)
    std::vector<double> windowedPSDBuffer; //Buffer Vector For The Truncated "Windowed' PSD Calculation
    std::vector<double> hannCoeffs; //Container For Hann Window Coefficients
    std::vector<double> windowPSDBuffer;

    std::vector<std::complex<double>> fftBuffer; //Populated With IQ Data From FFT Member Method (Wrapper Around FFTW3 Library)
    std::vector<std::complex<double>> iqDataWindowed; //FFT IQ Data After It Has Passed Through Windowing Algorithm



    fftw_plan fftPlan; //FFT Plan Object - Need This To Persistent Between Function Calls For Speed
    fftw_complex* inData; //Input Data Buffer To FFTW3 - Constant, As We Do Not Manipulate The Inputs Directly
    fftw_complex* outData; //Output Data Buffer To FFTW3






};
#endif // rfUtilities_H