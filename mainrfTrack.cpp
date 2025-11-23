// SplashRF.cpp : Defines the entry point for the application.
//
#include <complex>
#include <iostream>
#include "rfUtilities/rfSimpleUtilities.h"
#include "rfUtilities/rfUtilities.h"
#include "rfUtilities/limeSDR.h"
#include "rfTrack.h"
#include <sched.h>
#include <unistd.h>
#include "cubeOrange.h"

using namespace std;
using namespace rfMath;


int main()
{
    cpu_set_t cpuset;
    CPU_ZERO(&cpuset);

    int targetCore = 2;  // 👈 Core index (0 = first core)
    CPU_SET(targetCore, &cpuset);
    int c = 4;

    limeSDR directionalAntenna("../inputFiles/limeSDRConfig_Directional.txt");
    directionalAntenna.callStack();
    rfTrack Tracker1("../inputFiles/rfTrackConfig.txt");
    Tracker1.runInitialTrackingLoop(directionalAntenna.getStream(),directionalAntenna.getSampleRate(),directionalAntenna.getCenterFrequency());
    Tracker1.runContinuousTrackingLoop(directionalAntenna.getStream(),directionalAntenna.getSampleRate(),directionalAntenna.getCenterFrequency());
    return 0;
}