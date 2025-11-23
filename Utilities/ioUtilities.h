// rfUtilities.h - Declaration
// Contains Various Lightweight Functions For File I/O Operations
// Written by Brandon Braswell
// Last Updated: 10/15/2025

#ifndef ioUtilities_H
#define ioUtilities_H

#include <string>
#include <vector>
#include <map>
#include <utility>  // for std::pair
#include <arpa/inet.h> //For Endianess Conversion Functionality


//Function Definitions
std::map<std::string, std::string> readInputFile(std::string); //Parse Project Specific Input Files
std::vector<double> parseVectorFromString(std::string); //Parse String And Return A Vector i.e. "[915,918]" -> {915.0f, 918.0f};
bool convertStrtoBool(std::string); //Convert String Of True / False To A True Boolean Value
std::pair<std::string, int> parseConnectionInfo(std::string); //Split Connection Info String And Get Variables Types Required By System Socket Function Calls
uint64_t htonll(uint64_t value); //Convert 64 Bit Float At Computers Native Byte Order -> 64 Bit Big Endian Network Byte Order

#endif //ioUtilities_H