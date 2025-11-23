# -*- coding: utf-8 -*-
"""
Created on Wed Nov 12 08:44:51 2025

@author: brazw
"""
import numpy as np
import pandas as pd
import matplotlib.pyplot as plt

def createTimeVector(duration):
    #Create The Time Vector - Duration = Number Of Minutes
    #Resolution Fixed In Seconds
    time = np.linspace(0,duration*60,duration*60) #Resolution At Every Second
    return time

def updateTargetPosition(targetTheta,timeDelta,targetOmega):
    #Update Target Position In Reference To The Origin Of The Circular Profile
    targetTheta = (targetTheta + (targetOmega * timeDelta)) % 360  #Account For Angle Wrapping (Must Be 0 -> 360)
    return targetTheta

def updateAircraftHeading(sweepFlag, maneuverFlag, previousHeading, timeDelta, aircraftYawRate, sweepDirection, sweepLimits, sweepIncrement, beamSweep,
                          truthBearing, currentSweepExtent):

    # Updates The Aircraft Heading When Either Sweeping To Find A Target, Maneuvering Towards The Target, Or Essentially Does Nothing If We Are In A Wait Period

    if sweepFlag: #If The Aircraft Is Sweeping, Update The Direction Based On The Current Phase Of The Sweep
        if sweepDirection == 'ClockWise': #This Is The First Part Of The Sweep
            newHeading = previousHeading + (aircraftYawRate * timeDelta) #Increment The Heading (Clockwise Is Positive)
        else:  # CounterClockwise - Subtract From The Current Heading
            newHeading = previousHeading - (aircraftYawRate * timeDelta) #De-Increment The Heading In The Opposite Direction

        newHeading = normalize360(newHeading)  # Normalize Heading To 0–360 Based on Our Sign Convention

        angleError = normalize180(truthBearing - newHeading) # Compute The Signed Angle Error From Our Now Current Heading And The Truth Bearing To The Target

        if abs(angleError) <= beamSweep: #Check For A Successful Detection Within The Pre-Defined User Bounds
            sweepFlag = 0 #Set The Sweep Flag To False Since We No Longer Need To Sweep
            maneuverFlag = 1 #We Need To Toggle This On Because Now We Have The Actually Maneuver To The Correct Heading
            currentSweepExtent = 0.0 #Initialize This Variable Because We Need To Sweep

            return newHeading, maneuverFlag, sweepFlag, sweepDirection, sweepLimits, currentSweepExtent

        else: #We Have Yet To Detect The Target

            if abs(currentSweepExtent) >= sweepLimits: #If We Have Exceeded The Sweep Limits, Than We Need To Reverse The Sweep Direction And Re-Attempt
                if sweepDirection == 'ClockWise':
                    sweepDirection = 'CounterClockWise' #Flip

                else: #We Are Counter-Clockwise, Flip To Clockwise
                    sweepDirection = 'ClockWise'

                    # Finished both sides without detection → expand search limits
                    sweepLimits = sweepLimits + sweepIncrement
                    currentSweepExtent = 0.0

            # Track cumulative sweep movement
            if sweepDirection == 'ClockWise':
                currentSweepExtent += aircraftYawRate * timeDelta   # positive extent for CW
            else:
                currentSweepExtent -= aircraftYawRate * timeDelta   # negative extent for CCW


            return newHeading, maneuverFlag, sweepFlag, sweepDirection, sweepLimits, currentSweepExtent

    elif maneuverFlag: #If We Are No longer Sweeping, Than We Are Trying to Maneuver Toward The Target
        angleError = normalize180(truthBearing - previousHeading) #Once Again Compute The Signed Angle Error Between Truth And Our Current Heading

        if abs(angleError) <= aircraftYawRate: # If Our Desired Heading Change Is Within 1 Second Kinematic Bounds Of The Turn Rate - Just Go To It
            newHeading = truthBearing #The Sim Doesnt Go Below 1 Second In Resolution, So The Airplane Will Achieve The Correct Heading
            maneuverFlag = 0 #We Are Done Maneuvering, Set The Flag Back To False

        else: #The Turn Will (Or Is) Taking Multiple Frames To Complete
            turn = np.sign(angleError) * aircraftYawRate * timeDelta #Compute The Maximum Possible Turn Amount For This Frame
            newHeading = (previousHeading + turn + 360) % 360

        return newHeading, maneuverFlag, sweepFlag, sweepDirection, sweepLimits, currentSweepExtent

    else: #The Aircraft Is Not Turning
        newHeading = previousHeading #Do Not Update The Heading
        return newHeading, maneuverFlag, sweepFlag, sweepDirection, sweepLimits, currentSweepExtent



def updateAircraftPosition(timeDelta,aircraftVelocity,aircraftHeading,aircraftX,aircraftY):
    #Compute The New X-Y Position Of The Aircraft In The 2-D Inertial Frame
    headingRad = np.radians(aircraftHeading) #Convert Heading Angle To Radians
    aircraftX = aircraftX + ((aircraftVelocity * timeDelta) * np.cos(headingRad)) #Get The X Component
    aircraftY = aircraftY + ((aircraftVelocity * timeDelta) * np.sin(headingRad)) #Y Component
    return aircraftX,aircraftY


def updateRelativeLoiterOriginPosition(LoiterX, LoiterY, aircraftX, aircraftY):
    #Returns The Relative X,Y Of The Loiter Circle With Respect To The Airplanes X-Y Coordinates
    relativeLoiterX = LoiterX - aircraftX #Aircraft Is Moving Towards The Circle
    relativeLoiterY = LoiterY - aircraftY #Aircraft Is Moving Up

    return relativeLoiterX, relativeLoiterY


def computeRelativeBearing(targetTheta,loiterRadius,loiterOriginX,loiterOriginY):
    #Compute The Relative Bearing Angle Between The Airplane And The Target In The 2DOF
    targetThetaRad = np.radians(targetTheta) #Convert Target Theta To Radians
    bearingRad = np.arctan2( (loiterOriginY + loiterRadius*np.sin(targetThetaRad)),(loiterOriginX + loiterRadius*np.cos(targetThetaRad)))
    bearingDegrees = (np.degrees(bearingRad) + 360) % 360 #Normalize To 360 Degree Circle
    return  (360 - bearingDegrees) % 360

def normalize360(angle):
    #Normalize +/- Angle Calculations To 360 Degrees
    return angle % 360

def normalize180(angle):
    #Return Signed Angles +/- 180 Degrees (Needed For Error Calculations)
    return ((angle + 180) % 360) - 180


def runSimLoop(simTime,targetOmega,targetInitialTheta,loiterRadius,relativeLoiterXinitial,relativeLoiterYinitial,aircraftVelocity,aircraftHeadinginitial,aircraftYawRate,
               sweepLimits,sweepIncrement,beamSweep,sweepInterval):

    #Convert The Aircraft Speed Into KM/S
    aircraftVelocity = aircraftVelocity * 0.000277778 #kmh -> kms
    sweepInterval = sweepInterval * 60 #minutes -> seconds

    #Controls The Looping Through The Simulation
    sweepFlag = 0 #Indicates The Aircraft Is Direction Finding
    sweepDirection = 'ClockWise'
    maneuverFlag = 0 #Indicates That The Aircraft Is Driving To The Detected Heading
    sweepTimeTag = 0 #Time Stamp At Which The Aircraft Last Completed A Sweep
    currentSweepExtent = 0.0 #Current Upper Bounds Of The Aircraft Heading Sweep For The Search Pattern

    #Useful Containters For Outputs
    timeHistory = list()
    targetThetas = list()
    truthBearings = list()
    bearingErrors = list()
    aircraftHeadings = list()
    aircraftXPositions = list()
    aircraftYPositions = list()
    relativeLoiterXPositions = list()
    relativeLoiterYPositions = list()
    sweepFlags = list()
    maneuverFlags = list()

    simData = pd.DataFrame(columns=['Truth_Bearings','Aircraft_Headings','Aircraft_X','Aircraft_Y','Relative_Loiter_X','Relative_Loiter_Y'])


    for i in range(0,len(simTime)): #Iterate Over All Of The Time Frames
        #First Update The Target Heading Within The Circle
        timeHistory.append(simTime[i])

        if i == 0: #This Is The First Frame Of The Simulation

            #Compute The Loiter Patterns X,Y Relative To The Inertial Frame And The Targets Position Along The Loiter Curve
            targetTheta = targetInitialTheta #No Time Has Elapsed So This Value Is The Initial Position
            targetThetas.append(targetTheta) #Store The Value In The Time History List

            LoiterX = relativeLoiterXinitial  #Keep This Here For Sanity, Loiter Circles CenterPoint Hasnt Moved These Will Update WRT To Inertial Frame
            LoiterY = relativeLoiterYinitial  #Again, Keep This Here For Sanity - These Will Update WRT To The Intertial Frame

            #Log The Initial Positions Of The Circular Loiter Pattern Origin In The Time History Lists
            relativeLoiterXPositions.append(LoiterX)
            relativeLoiterYPositions.append(LoiterY)

            truthBearing = computeRelativeBearing(targetTheta,loiterRadius,LoiterX,LoiterY) #Computer The True Bearing For This Frame - Degrees
            truthBearings.append(truthBearing) #Add This To The History Of Truth Bearings

            #Set The Aircraft Heading - Note We Are Going To Be Sweeping Next Frame For The First Time
            aircraftHeading = aircraftHeadinginitial #Set To Initial Heading
            aircraftHeadings.append(aircraftHeading) #Log The Value In The Time History List

            bearingErrors.append(normalize180(aircraftHeading-truthBearing)) #Store The Error Between Where The Aircraft Is Pointed, And Where The Target Is

            #Assume That The Aircraft Always Starts At The Origin Of The Intertial Frame
            aircraftX = 0
            aircraftY = 0

            #Log The Positions In The Time History List
            aircraftXPositions.append(aircraftX)
            aircraftYPositions.append(aircraftY)

            #Since The Sim Starts With The Target And Aircraft At Relative Boresight (Aircraft Heading = True Bearing Angle), We Shouldnt Trigger An Initial Sweep
            #This Is Grounded In The Assumption That The Aircraft Will Perform A 360 Degree Sweep Prior To Entering Into Forward Flight Mode
            sweepFlags.append(sweepFlag) #Store The Sweep Flag Value For The Current Iteration
            maneuverFlags.append(maneuverFlag) #Store Any Changes To Maneuver Flag (Should Retain Its Original Value In The First Frame)

        else: #This Is Not The First Iteration Of The Simulation, So We Must Compute The Delta Dynamics Ourselves

            #Check To See If We Are Actively Sweeping - If We Are Not, Make Sure We Sweep Every Interval As Defined By The User
            if sweepFlag == 0: #If We Are Not Sweeping
                if simTime[i] - sweepTimeTag >= sweepInterval: #Check To See If Enough Time Has Elapsed
                    sweepFlag = 1 #Set The Sweep Flag To True To Initiate A Sweep
                    sweepTimeTag = simTime[i] #Store The Time Tag For This Frame As We Will Start The Sweep Here
                    currentSweepExtent = 0.0 #Reset The Sweep Extent
                    sweepDirection = "ClockWise"



            #First, Compute Where The Target Is Now, Relative To Its Loiter Pattern
            timeDelta = simTime[i] - simTime[i-1] #Compute Delta T - Will Be The Same For Every Iteration, But Still That Might Change
            targetTheta = updateTargetPosition(targetTheta,timeDelta,targetOmega) #Relative Position In The Loiter Pattern
            targetThetas.append(targetTheta) #Log The Angle For This Iteration

            #Next We Must Compute Where The Airplane Has Moved To
            aircraftHeading,maneuverFlag, sweepFlag, sweepDirection, sweepLimits,currentSweepExtent = updateAircraftHeading(sweepFlag,maneuverFlag,aircraftHeading,timeDelta,aircraftYawRate,sweepDirection,sweepLimits,sweepIncrement,beamSweep,truthBearings[i-1],currentSweepExtent)
            aircraftHeadings.append(aircraftHeading) #Log The Value For This Iteration

            #Determine Where The Aircraft Is Now In X and Y
            aircraftX,aircraftY = updateAircraftPosition(timeDelta,aircraftVelocity,aircraftHeading,aircraftX,aircraftY)

            #Log The Positions For The Current Iteration
            aircraftXPositions.append(aircraftX)
            aircraftYPositions.append(aircraftY)

            #Determine Where The Loiter Circle Origin Is Now With Respect To The Aircraft
            relativeLoiterX, relativeLoiterY = updateRelativeLoiterOriginPosition(LoiterX, LoiterY, aircraftX, aircraftY)

            #Log The Relative Positions Of The Loiter Pattern Origin With Respect To The Aircraft For This Current Iteration
            relativeLoiterXPositions.append(relativeLoiterX)
            relativeLoiterYPositions.append(relativeLoiterY)

            #Now Compute The Truth Bearing Angle To The Target
            truthBearing = computeRelativeBearing(targetTheta,loiterRadius,relativeLoiterX,relativeLoiterY) #Update The Truth Bearing
            truthBearings.append(truthBearing) #Add This To The History Of Truth Bearings

            #Store The Bearing Error For This Frame
            bearingErrors.append(normalize180(aircraftHeading-truthBearing)) #Store The Error Between Where The Aircraft Is Pointed, And Where The Target Is

            sweepFlags.append(sweepFlag) #Store Any Changes To The Sweep Flag For The Current Iteration
            maneuverFlags.append(maneuverFlag) #Store Any Changes For The Maneuver Flag In The Current Iteration




    mergePlot = relativeLoiterXinitial/aircraftVelocity #Time It Will Take To Enter Within The Loiter Circle
    mergePlotX = np.linspace(mergePlot,mergePlot,100)
    mergePlotY = np.linspace(0,370,100)

    #Truth Bearing Angle Vs Target
    plt.plot(timeHistory, truthBearings, label = 'Truth Bearings')
    plt.plot(timeHistory, aircraftHeadings, label = 'Vehicle Heading')
    plt.plot(mergePlotX,mergePlotY, label = 'Loiter Boundary', linestyle='dashed')

    plt.xlim(1090, 1200)


    # Add labels and title for clarity
    plt.xlabel("Time in Seconds")
    plt.ylabel("Bearing Angles in Degrees")
    plt.title("Bearing Angle Vs. Aircraft Heading Angle \n Sweeping Every 2 Minutes")
    plt.grid(True)


    # Display the plot
    plt.legend()
    plt.show()


if __name__ == '__main__':
    #Define Simulation Inputs
    simMinutes = 30 #Simulate 15 Minutes Of Flight Time
    targetOmega = 0.48 #Degrees Per Second - Constant
    targetInitialTheta = 0 #degrees
    loiterRadius = 1 #km
    relativeLoiterXinitial = 10 #km
    relativeLoiterYinitial = 0 #km (Assume We Are At Boresight On Sim Initialization)
    aircraftVelocity = 40 #km/h - constant
    aircraftHeadinginitial = 0 #Assume Boresight At Sim Initialization
    aircraftYawRate = 10 #deg/sec - Assume Constant With Instantaneous Acceleration
    sweepLimits = 45 # +/-degrees
    sweepIncrement = 5 #degrees magnitude
    beamSweep = 5 #degrees - Amount Airplane Must Overshoot The Target Bearing To Capture Peak Signal
    sweepInterval = 2 #minutes

    simTime = createTimeVector(simMinutes) #Get The Vector Of Time (Frames) For The Sim
    runSimLoop(simTime,targetOmega,targetInitialTheta,loiterRadius,relativeLoiterXinitial,relativeLoiterYinitial,aircraftVelocity,aircraftHeadinginitial,aircraftYawRate,
               sweepLimits,sweepIncrement,beamSweep,sweepInterval)







