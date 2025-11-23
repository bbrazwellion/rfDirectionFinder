# -*- coding: utf-8 -*-
"""
RF Detect Metric Continous Plot Utility
Created on Fri Sep 24 2025
Created by Brandon Braswell
Version 1 - 10/24/2025 - Initial Creation - Very Much Still A Work In Progress
"""
import threading
import socket
import struct
from datetime import datetime, timezone
import numpy as np
import matplotlib
import matplotlib.pyplot as plt
matplotlib.use("TkAgg")  # or "QtAgg" if you have PyQt installed
import time



def convertDateTime(milisecondsSinceEpoch):
    #Purpose Of This Function Is The Convert Time In MiliSeconds Since Epoch Into Current Data and Time
    seconds = milisecondsSinceEpoch / 1000.0 #Convert To Seconds From MiliSeconds - What Python Expects
    dateTime = datetime.fromtimestamp(seconds, tz=timezone.utc) # Convert To A Datetime - UTC Time
    return dateTime


def downSample(data,dataType):
    #The Purpose Of This Function Is To DownSample The Large RF DataSets For Ease Of Data Analysis, And To Speed Up Visualization
    binSize = 512 #This Is Something That Will Be Manually Tuned, And Somewhat Subjective
    sampleNumber = len(data)//binSize #//Rounds To Nearest Whole Number - Learned Something Here
    binnedData = data[:sampleNumber*binSize].reshape(sampleNumber, binSize) #Throw Out Any One Off Remainder Before Shaping

    if dataType == 2: #If This Is PSD Data, We Want To Take The Maximum Power Within The Bin DownSample
        return binnedData.max(axis=1)

    else: #Otherwise Just Do A Normal DownSampling
        return binnedData.mean(axis=1) #Take The Average Bin Value By Default - Such As The Frequency Bins


def receiveMessage(socket,byteNumber):
    #Receive The TCP Message From The Host - Helper Function
    data = b'' #Creates An Empty Byte Object (About To Populate It)
    while len(data) < byteNumber: #Iterate Until We Receive All The Intended Bytes In The Message
        packet = socket.recv(byteNumber - len(data)) #Read All Bytes That Are Still Missing
        if not packet: #Error Handling
            raise ConnectionError("Socket Connection Closed Before All Data Was Received")
        data += packet #Append The Packetized Information To The Bytes Object
    return data #Returned The Message Received


def processHeaderMessage(s,headerFormat,headerSize,rfData):
    #Process Raw Message From Bytes To Double Values, Strings, Etc.
    rawHeader = receiveMessage(s, headerSize) #Get The Raw Header Message In Bytes
    dataSize, dataType, timeStamp = struct.unpack(headerFormat, rawHeader) #Convert From Bytes To The Appropriate Data Format

    if dataType == 1: #This Is An Incoming FFT Frequency Bin Message
        rfData["freqBinsTimeStamps"].append(convertDateTime(timeStamp)) #Convert To UTC Time Before Storing
        return s,dataType,dataSize,rfData #Return The DataType Identifier

    elif dataType == 2: #This Is An Incoming PSD Data Message
        rfData["psdCalculationTimeStamps"].append(convertDateTime(timeStamp)) #Convert To UTC Time Before Storing
        return s,dataType,dataSize,rfData #Return The DataType Identifier

    elif dataType == 3: #This Is An Incoming Detection Data Message
        rfData["detectionTimeStamps"].append(convertDateTime(timeStamp)) #Convert To UTC Time Before Storing
        return s,dataType,dataSize,rfData #Return The DataType Identifier

    else:
        print("Received A Header Message That Was Not Recognized By The Script: Closing Connection")
        s.close() #Terminate The Socket Connection
        return s,dataType,dataSize,rfData


def processPayloadData(s,incomingIdentifier,dataSize,rfData):
    #Process Raw Payload Message And Update Datastructure Depending On The DataType Received
    rawPayload = receiveMessage(s, dataSize) #Get The Raw Payload Data In Bytes
    data = np.frombuffer(rawPayload, dtype=np.float64) #Convert The Data From Bytes Into 64 Bit Floating Point Integers

    if incomingIdentifier == 1: #This Is FreqBin Data
        rfData["freqBinsData"]=data #Store The Frequency Bin Vector - After DownSampling
        rfData["freqBinMessagesReceived"] = rfData["freqBinMessagesReceived"] + 1 #Increment The Messages Received Counter
        return s,rfData

    elif incomingIdentifier == 2: #This Is PSD Data:
        rfData["psdData"]=data #Store The PSD Data Vector - After DownSampling
        rfData["psdDataMessagesReceived"] = rfData["psdDataMessagesReceived"] + 1 #Increment The Messages Received Counter
        return s,rfData

    elif incomingIdentifier == 3: #This Is Detection Data
        if dataSize > 0: #We Actually Received Detection Data
            splitIdx = len(data)//4 #Input Data Of This Type Will Always Be Divisible By 3, As It Is 3 Vectors Of Equal Length Concatenated Together
            rfData["detectedFrequencies"] = data[:splitIdx] #First Third Are The Unique Frequency Bins Of The Detections
            rfData["BinIndexes"] = data[splitIdx:2*splitIdx] #Second Index Are The Corresponding Bin Indexes Of The PSD
            rfData["historicalDetectCount"] = data[splitIdx*2:3*splitIdx] #Third Values Are The Complete Running Totals Of the Frequency Detections
            rfData["recentDetectionCount"] = data[3*splitIdx:] #The Last Third Are The Active Totals (Ill Increment Down Once Signals Drop Off)
            rfData["detectionMessagesRecieved"] = rfData["detectionMessagesRecieved"] + 1 #Increment The Messages Received Counter
            return s,rfData

        else: #No Detection Data Was Sent - Meaning Nothing Has Been Detected Yet
            return s,rfData #Just Move On


    else:
        print("Received Raw Data Message That Was Not Recognized By The Script: Closing Connection") #Theoretically We Should Never Hit This If This Script Is Up To Date
        s.close() #Terminate The Socket Connection
        return s,rfData


def createTable(rfData):
    #Create A Table For A Figure's Subplot
    columns = ['Frequencies Detected in Hz']


    # Create table
    table = ax_table.table(
        cellText=cell_text,
        rowLabels=rows,
        colLabels=columns,
        loc='center'
    )
    table.scale(1.2, 1.2)
    ax_table.axis('off')  # Hide axes


def createPSDFigure(rfData):
    plt.ion() #Turn On Interactive Mode In The Plot Widget
    fig, ax = plt.subplots(figsize=(10, 4))
    line, = ax.plot(rfData["freqBinsData"], rfData["psdData"], color='cyan', linewidth=1.5)
    ax.set_xlabel("Frequency (Hz)")
    ax.set_ylabel("Power (dB) / Hz")
    ax.set_title("Live PSD Monitor")
    ax.grid(True)
    fig.canvas.draw()
    plt.show(block=False)
    return fig, ax, line


def updateFigure(line,rfData,fig,ax):
    #Updates The Plot With New PSD Data Measurements
    line.set_ydata(rfData["psdData"])
    ax.relim()              # <--- recompute limits
    ax.autoscale_view(scalex=False, scaley=True)     # <--- rescale view
    #plt.ylim(-90, -70)  # Set y-axis limits from -1 to 1
    fig.canvas.draw()
    fig.canvas.flush_events()
    #time.sleep(0.001)  # Controls refresh rate
    return


def socketReader(s,headerFormat,headerSize,rfData):
    #Continously Read Data From The Socket Connection In The Background Thread, So We Dont Block The Plot From Iteratively Updating
    while True:
        s,dataType,dataSize,rfData = processHeaderMessage(s,headerFormat,headerSize,rfData)
        s,rfData = processPayloadData(s,dataType,dataSize,rfData)



def streamData(s,headerFormat,headerSize,rfData):
    #Read Header Messages, Payload Data, And Populate The rfData Dictionary
    #The Message Order Is Pre-Defined - Freq Bin Data Will Only Be Sent Once, Unless It Changes - Handled On The Server Side
    s,dataType,dataSize,rfData = processHeaderMessage(s,headerFormat,headerSize,rfData) #Process Header Messages Coming From rfDetect
    s,rfData = processPayloadData(s,dataType,dataSize,rfData) #Process Raw Data (Second Message) Coming From rfDetect

    #The Next Messages Will Be PSD Data
    s,dataType,dataSize,rfData = processHeaderMessage(s,headerFormat,headerSize,rfData) #Process Header Messages Coming From rfDetect
    s,rfData = processPayloadData(s,dataType,dataSize,rfData) #Process Raw Data (Second Message) Coming From rfDetect

    #The Third Message Will Be Detection Data
    s,dataType,dataSize,rfData = processHeaderMessage(s,headerFormat,headerSize,rfData) #Process Header Messages Coming From rfDetect
    s,rfData = processPayloadData(s,dataType,dataSize,rfData) #Process Raw Data (Second Message) Coming From rfDetect

    #Now, We Need To Create The Initial Plot Of Data Once We Have Received The First Measurement
    fig, ax, line = createPSDFigure(rfData)

    #Start Background Thread For Reading Socket Data
    #bgThread = threading.Thread(target=socketReader, args=(s,headerFormat,headerSize,rfData), daemon=True)
    #bgThread.start()

    temp=list()

    #Finally, Continually Receive Data And Update The Plot
    while True:
        s,dataType,dataSize,rfData = processHeaderMessage(s,headerFormat,headerSize,rfData) #Process Header Messages Coming From rfDetect
        s,rfData = processPayloadData(s,dataType,dataSize,rfData) #Process Raw Data (Second Message) Coming From rfDetect
        updateFigure(line,rfData,fig,ax) #Update The Figure With The New Measurements



def connectToTCP(hostIp,port,headerFormat,headerSize):
    #Main Callstack For Reading Data From The Host (In This Case RF Detect)

    #Initialize Container Variables Within A Pandas DataFrame
    #freqBinsTimeStamps - TimeStamp At Which FreqBins Information Was Calculated - Miliseconds since Epoch
    #psdCalculationTimeStamps - TimeStamp At Which PSD Calculation Was Performed - Miliseconds Since Epoch
    #freqBinsData - #Frequency Bin Vector From FFT Processing Of IQ Signals From Lime SDR
    #freqBinMessagesReceived - #Just A Counter, Used For Data Pruning
    #psdData - #PSD Data Detected From LimeSDR
    #psdDataMessagesReceived - #Just A Counter, Used For Data Pruning


    rfData = { "freqBinsTimeStamps" : list(), "psdCalculationTimeStamps" : list(), "detectionTimeStamps": list(), "freqBinsData" : list(), "psdData" : list(),
               "detectedFrequencies" : list(), "historicalDetectCount" : list(), "recentDetectionCount" : list(), "freqBinMessagesReceived" : 0, "psdDataMessagesReceived" : 0,
               "detectionMessagesRecieved" : 0}


    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as s: #Create The Socket Connection
        s.connect((hostIp, port)) #Connect To The Host Server (RF Detect In This Case)
        streamData(s,headerFormat,headerSize,rfData) #Read The Incoming Messages

    return;



if __name__ == '__main__':
    #hostIp = '192.168.55.1'  # The server's hostname or IP address
    #hostIp = '10.147.20.181'  # The server's hostname or IP address
    hostIp = '10.147.18.25'
    port = 49152          # The port used by the server
    headerFormat = '!I H Q'   # ! = network (big-endian); uint32, uint16, uint64
    headerSize = struct.calcsize(headerFormat)  # should be 14

    test = connectToTCP(hostIp,port,headerFormat,headerSize)
