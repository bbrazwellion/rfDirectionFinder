// rfSimpleUtilities.cpp - Declaration
// Contains Various Basic RF Functions and Mathematical Utilities to Facilitate Computation and Processing of Complex Data
// Stripping Away From The rfUtilities Class For Best Code Practice
// Written by Brandon Braswell
// Last Updated: 10/21/2025

#ifndef PIDS_RF_RFSIMPLEUTILITIES_H
#define PIDS_RF_RFSIMPLEUTILITIES_H

#include <complex>
#include <vector>
#include <numbers> //Needed For Pi
#include <cmath> // Needed For FMOD

namespace rfMath {
    inline double computeLinGain(const std::complex<double>& input) {
        return std::abs(input); //Returns Sqrt (Real^2 + Img ^2)
    }

    inline double computeGaindB(const std::complex<double>& input) {
        return 20.0 * std::log10(std::abs(input)); //Returns Gain in dB
    }

    inline double computePhaseDeg(const std::complex<double>& input) {
        return std::arg(input) * 180.0 / std::numbers::pi; //Really arctan(b/a)
    }

    inline double GHztoHz(double input) {
        return input * 1e9; //Simple Conversion From GHz to Hz
    }

    inline double MHztoHz(double input) {
        return input * 1e6; //Simple Conversion From MHz to Hz
    }

    inline double rad2Deg(double input) {
        return input * (180.0 / std::numbers::pi); //Radians To Degrees
    }

    inline double deg2Rad(double input) {
        return input * (std::numbers::pi / 180.0); //Radians To Degrees
    }

    inline double wrapDegrees(double angle) {
        angle = std::fmod(angle, 360.0); //Wraps Angles Within +/-360 Regardless Of Positive Or Negative Values
        if (angle < 0)
            angle += 360.0;
        return angle;
    }

    inline double angleDiffDeg(double current, double previous) {
        double diff = std::fmod((current - previous + 540.0), 360.0) - 180.0;
        return diff;
    }
}

#endif //PIDS_RF_RFSIMPLEUTILITIES_H