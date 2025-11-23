# -*- coding: utf-8 -*-
"""
Directional Antenna Napkin Math
"""
import numpy as np
import matplotlib.pyplot as plt


def kFactor(frequency):
    #Compute The Wave Number Of The Given Frequency
    k = (2*np.pi*(frequency*1e6))/3.0e8 #Freq = Hz, C = m/s
    return k

def calculateGaindB(iq):
    #Calculate Gain Of The Complex Number
    #Assume For Now That The Complex Number Is A Power Ratio (20*log10)
    mag = np.abs(iq)
    return 20*np.log10(np.maximum(mag, 1e-12)) #Prevent Log Zero Shit

def calculateWavelength(frequency):
    #Calculate Wavelength From A Provided Frequency
    lamb = 3e8/(frequency*1e6)
    return lamb

def normDB(arr):
    mag = np.abs(arr)
    peak = np.max(mag)

    if peak < 1e-15: # completely zero pattern (should produce -inf dB)
        return -200*np.ones_like(mag)

    return 20 * np.log10(mag / peak)

def createNotionalRDP(thetaVec, phiVec, orientation):
    #Create Notional Dipole Antenna RDP To Evaluate Different Reflector Angles On
    z = 1.12 + 1.12j  # Base Cmplex Field (2 dBi-ish, 45° phase)

    # Make 2D Grids of Angles
    theta_grid, phi_grid = np.meshgrid(thetaVec, phiVec, indexing='ij')
    theta_rad = np.deg2rad(theta_grid)
    phi_rad   = np.deg2rad(phi_grid)

    if orientation == 'Vertical': # Short Vertical Dipole Along +z, Above an Infinite Ground Plane:
        E = np.cos(theta_rad)
        E = np.where(theta_grid >= 0, np.maximum(E, 0.0), 0.0)

    else:  # 'Horizontal' dipole along +x - Trying To  Simulate Rotation
        cos_theta = np.cos(theta_rad)
        cos_phi   = np.cos(phi_rad)
        E = np.sqrt(1.0 - (cos_theta * cos_phi)**2)


    RDP = z * E.astype(np.complex128)
    return RDP

def CornerReflectorApproximation(theta, phi, reflectorAngle, k, d):
    #Multiple Image Iterative Method For Corner Reflectors
    phi = np.deg2rad(phi) #Convert Azimuth To Radians
    alpha = np.deg2rad(reflectorAngle) / 2 #Get the Half Angle Of The Reflector Wall Angle (Need Radians)
    dmeters = d * (3e8 / (915e6))  # convert d in wavelengths to meters

    M = 20 #Number Of Iterations To Run The Iterative Method (Really The First Amount Of N Terms, Will Be Doubled For Each Side)
    arrayFactor = 0 #Initialize The Scale Factor Container (Will Be Updated Iteratively)

    for m in range(-M, M+1): #Run The Iterative Method M*2 Times (Once Per Side Of The Field), Index For Each Image Dipole
        s = (-1)**m #Flip Sign Each Iteration
        phi_m = phi - m*alpha
        phase = k * dmeters * np.cos(phi_m)
        arrayFactor += s * np.exp(1j*phase)
    return arrayFactor


def CalculateReflectorLength(wavelength):
    #Ideally We Would Want 1 Lambda, But ROT It Should Be ~0.6 Lambda
    return 0.60 * wavelength #Wavelength Should Be In Meters


def createDirectionalRDP(reflectorAngle,baseRDP,frequency,thetaVec,phiVec, elementDistance):
    #Estimate The Directional RDP Deformation For The Given Reflector Angle And Vertex Distance D (Where D Is % Wavelength)
    k = kFactor(frequency) #Get The Waveform K Factor For THe Given Frequency
    outputRDP = np.zeros((len(thetaVec),len(phiVec)),dtype=np.complex128) #Size The Output Container
    for i in range(0,len(thetaVec)): #Iterate Over Theta
        for j in range(0,len(phiVec)): #Iterate Over Phi
            outputRDP[i,j] = baseRDP[i,j] * CornerReflectorApproximation(thetaVec[i], phiVec[j], reflectorAngle, k, elementDistance) #Scale The Baseline RDP By The Estimation
    return outputRDP


def plotDirectionalRDPs(reflectorAngles,frequency,elementDistance,notionalRDP,thetaVec,phiVec,thetaIndex):
    #Generate Plot Comparisons Of Different Infinite Reflector Walls At A Given Frequency, AND Antenna Element Distance As A Ratio Of Wavelength
    #First Plot The Baseline RDP (Used For Reference)
    plt.plot(phiVec, normDB(notionalRDP[thetaIndex,:]) , label='Baseline RDP') #Note, 90 = Theta 0, ThetaVec = -90 to 90

    for angle in range(0,len(reflectorAngles)):  #Calculate And Plot All Of The Theoretical RDPs At Theta = 0 Degrees Across Phi For The Provided Reflector Angles
        labelString = str(reflectorAngles[angle]) + " Degree Reflector Angle"
        rdp = createDirectionalRDP(reflectorAngles[angle],notionalRDP,frequency,thetaVec,phiVec,elementDistance)
        plt.plot(phiVec, normDB(rdp[thetaIndex,:]) , label=labelString)

    #Finish Annotating The Plot
    plt.xlabel("Azimuth (Phi) In Degrees")
    plt.xlim([-30,30])#Keep This Narrow As We Are Focused On Directionality
    plt.ylim([-8,2])#Keep This Narrow As We Are Focused On Directionality
    plt.ylabel("Normalized Field Pattern in dB")
    plt.title("Ideal RDP Comparison: " + str(frequency) + " MHz, " + "Element Position = " + str(elementDistance) + " Wavelength \n" + " Assuming Infinite Reflector Wall Length")
    plt.grid(True)

    # Display the plot
    plt.legend()
    plt.show()

def plotFreqSweeps(reflectorAngles,frequencies,elementDistance,notionalRDP,thetaVec,phiVec):
    #Generate Plot Comparisons Of Different Infinite Reflector Walls At A Given Frequency, AND Antenna Element Distance As A Ratio Of Wavelength
    #First Plot The Baseline RDP (Used For Reference)

    for freq in range(0,len(frequencies)):  #Calculate And Plot All Of The Theoretical RDPs At Theta = 0 Degrees Across Phi For The Provided Reflector Angles
        labelString = str(frequencies[freq]) + " MHz"
        rdp = createDirectionalRDP(45,notionalRDP,frequencies[freq],thetaVec,phiVec,elementDistance)
        plt.plot(phiVec, normDB(rdp[thetaIndex,:]) , label=labelString)

    #Finish Annotating The Plot
    plt.xlabel("Azimuth (Phi) In Degrees")
    plt.xlim([-30,30])#Keep This Narrow As We Are Focused On Directionality
    plt.ylim([-8,2])#Keep This Narrow As We Are Focused On Directionality
    plt.ylabel("Normalized Field Pattern in dB")
    plt.title("Frequency Comparison At Fixed 45 Degree Reflector Angle")
    plt.grid(True)

    # Display the plot
    plt.legend()
    plt.show()

if __name__ == '__main__':
    thetaVec = np.linspace(-90,90,181) #Create RDP Plane: Azimuth
    phiVec = np.linspace(-180,180,361) #Create RDP Plane: Elevation


    #Analyze The Vertical / Traditional Reflector Method First
    notionalRDP = createNotionalRDP(thetaVec,phiVec,'Vertical') #Notional Hemispherical Pattern (Infinite Ground Plane Of Dipole Antenna)
    elementDistance = 0.20 #This Is A RATIO Of Wavelength Of The Provided Frequency (in MHz)
    thetaIndex = 90 #Plot Theta = 0
    frequency = 915 #MHz
    frequencies = [915,918,930,950,980,1000]
    reflectorAngles = [90,80,70,60,50,40] #Assumptions / Model Falls Apart Past 90 Degrees, This Is Upper Limit
    plotDirectionalRDPs(reflectorAngles,frequency,elementDistance,notionalRDP,thetaVec,phiVec,90)
    plotFreqSweeps(125,frequencies,elementDistance,notionalRDP,thetaVec,phiVec)








