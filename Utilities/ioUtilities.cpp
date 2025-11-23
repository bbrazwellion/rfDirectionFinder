// Utilities.cpp - Definition
// Contains Various Functions For Lightweight Project File/IO
// Written by Brandon Braswell
// Last Updated: 10/15/2025
#include <string>
#include <vector>
#include <map>
#include <iostream>
#include <sstream>
#include <fstream>
#include "ioUtilities.h"
#include <algorithm>
#include <cctype>
#include <utility>  // for std::pair
#include <arpa/inet.h>  // or Winsock2.h on Window

std::map<std::string, std::string> readInputFile(std::string fileHandle) {
    //The Purpose Of This Function Is To Parse Project Specific Input Files Of The Form: <variable> = <value>
    //Function Will Populate Map Of All Variable To Value Pairs (Which Will Be Adjudicated Within The Specific Classes
    //For Which They Are Intended

    //Initialize The Output Map
    std::map<std::string, std::string> variableValues; //Map = Container With Stored Value Pairs

    std::ifstream inputFile(fileHandle); // Attempt To Open The TextFile

    if (!inputFile.is_open()) { //If We Cant Open The Input File Than We Should Report An Error
        std::cerr << "Error opening file!" << std::endl;
        return variableValues; //Will Be Empty If This Fails
    } //endIF File Is Open

    else { //File Opened Success, Attempt To Parse
        std::string line; //Define Temporary Variable For Line Values While Parsing
        while (std::getline(inputFile, line)) {//Iterate Over Each Line
            size_t equalsPos = line.find('='); //Look For "=" Character
            if (line[0] == '/') { //Line Is A Comment
                continue; //Continue Iterating
            } //EndIf - Comment Detection

            else if (equalsPos != std::string::npos) { //Check To See If Line Contains "=", This Triggers A Variable Definition
                std::string variable = line.substr(0, equalsPos); //Pull The Portion Of The String With The Variable Name
                std::string value = line.substr(equalsPos + 1); //Pull The Portion Of The String With The Variable Value

                //Value String Needs To Be Split From Any Comments
                value.erase(value.find_first_of(";")); //Variable Definition Ends At ";"

                //Remove Any Leading Or Trailing Whitespace For Good Measure
                variable.erase(0, variable.find_first_not_of(" \t"));
                variable.erase(variable.find_last_not_of(" \t") + 1);
                value.erase(0, value.find_first_not_of(" \t"));
                value.erase(value.find_last_not_of(" \t") + 1);

                variableValues[variable] = value; //Store The Key-Value Pair In The Map
            } //endElseif Check For Specific Character Text Within String

            else  {
                continue; //Assume This Line Is A Comment And Continue To The Next Line
            } //endElse Character Not Found In String
        } //endWhile - Line Iteration
        inputFile.close(); // Close Configuration File
    } //endElse - File Has Been Opened Successfully
return variableValues; //Return The Populated Map
} //End of Function


std::vector<double> parseVectorFromString(std::string line) {
    //The Purpose Of This Function Is To Parse An Array Defined In An Input File Into A Standard Vector Of Double Precision Numbers
    //Format Specific To This Project in Input File: [900,1000] -> {900.0f, 1000.0f}
    std::vector<double> outputVector; //Initialize Output
    std::string segment; // To Store Each Number In Between Commas From The String

    std::istringstream iss(line); // Create A StringStream From The Line
    while (std::getline(iss, segment, ',')) { //Iterate And Push Back The Double Precision Numbers
           outputVector.push_back(std::stod(segment));
    } //endWhile - Comma Seperated Values Available To Be Read In Line
    return outputVector; //Return The Vector Of Doubles Parsed From The Line
} //End of Function

bool convertStrtoBool(std::string inputString) {
    //Convert A String Of True/False To A True Boolen Value - Stole This Code From The Internet
    bool b; //Initialize Output
    std::transform(inputString.begin(), inputString.end(), inputString.begin(), //Make The String Lower Case For Versatility
               [](unsigned char c){ return std::tolower(c); }); // Using a lambda for safety with std::tolower
    std::istringstream is(inputString); //Create A String Stream
    is >> std::boolalpha >> b;  // Cast The Lower Case String To A Boolean Value
    return b; //Should Now Be True Boolean True Or False
}// End of Function

std::pair<std::string, int> parseConnectionInfo(std::string line) {
    //Split Connection Info String And Get Variables Types Required By System Socket Function Calls - Input File Parsing
    //Expected Input Type Looks Like <ipAddr>:<port> In Standard String Format
    //Initialize Outputs
    std::string ipAddr; //10.192.168, etc.
    int port; //5890, System Expects Integer

    size_t equalsPos = line.find(':'); //Look For ":" Character, Signifying Port Number
    if (equalsPos != std::string::npos) { //Again, This Will Return True If It Does Exist
        ipAddr = line.substr(0, equalsPos); //Pull The Portion Of The String With The IP Address
        port = std::stoi(line.substr(equalsPos + 1)); //Pull The Portion Of The String With Port Number And Convert
    }//endIF - Parse String For ":" Character
    else { //Failed To Parse The String - Didn't Get The Expected Input
        std::cerr << "Error Parsing Connection Info!: Check Input File" << std::endl;
    } //endElse - Failure
    return {ipAddr,port};
} // End of Function


uint64_t htonll(uint64_t value) {
////Convert 64 Bit Float At Computers Native Byte Order -> 64 Bit Big Endian Network Byte Order
//I Copied This Function From The Internet, There Is No Built In System Utility For This
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__ //Note, These Are Pre-Processor Directives
        return (static_cast<uint64_t>(htonl(static_cast<uint32_t>(value & 0xFFFFFFFF))) << 32) |
               htonl(static_cast<uint32_t>(value >> 32));
#else
        return value; //This Is In The Correct Order Already
#endif
}// End Of Function