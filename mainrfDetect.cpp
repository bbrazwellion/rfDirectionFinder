// SplashRF.cpp : Defines the entry point for the application.
//
#include <complex>
#include <iostream>
#include "rfUtilities/rfSimpleUtilities.h"
#include "rfUtilities/rfUtilities.h"
#include "rfUtilities/limeSDR.h"
#include "rfDetect.h"
#include "rfTrack.h"
#include <sched.h>
#include <unistd.h>

using namespace std;
using namespace rfMath;



int main()
{
    cpu_set_t cpuset;
    CPU_ZERO(&cpuset);

    int targetCore = 3;  // 👈 Core index (0 = first core)
    CPU_SET(targetCore, &cpuset);
    /*
    cout << "Debugging Scripts" << endl;
    std::complex<float> z2(3.0, 4.0);

    float out;
    out = computeLinGain(z2);
    cout << "Linear Gain: " << out << "\n";

    out = computeGaindB(z2);
    cout << "Gain Computed In dB: " << out << "\n";

    out = computePhaseDeg(z2);
    cout << "Phase Computed In Deg: " << out << "\n";

    float freq;
    freq = 20; //GHz
    out = GHztoHz(freq);
    cout << "20 GHz is: " << out << " Hz \n";

    float freq2;
    freq2 = 20; //MHz
    out = MHztoHz(freq2);
    cout << "20 MHz is: " << out << " Hz \n";

    float radAngle;
    radAngle = 0.0174533; //Equivalent To One Degree
    out = rad2Deg(radAngle);
    cout <<"0.0174533 Radians is: " << out << " Degree \n";

    float degAngle;
    degAngle = 1; //Equivalent To One Degree
    out = deg2Rad(degAngle);
    cout << "1 Degree is: " << out << " Radians \n";
    */


    // Determine the number of available devices.
    // Pass NULL for the list parameter to only get the count.
    limeSDR radioOne("../inputFiles/limeSDRConfig_nonDirectional.txt");
    radioOne.callStack();
    rfDetect detectorOne("../inputFiles/rfDetectConfig.txt");
    detectorOne.runDetectionLoop(radioOne.getStream(),radioOne.getSampleRate(),radioOne.getCenterFrequency());
    return 0;
}