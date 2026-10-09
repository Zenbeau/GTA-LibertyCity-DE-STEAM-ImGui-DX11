#pragma once
#include <cstdint>

extern "C"
{
    extern uintptr_t moduleBase;
    
    // Godmode
    extern bool godmode_Flag;
    extern uintptr_t JumpBack0;
    
    // One Hit Kill
    extern bool ohk_Flag;
    extern uintptr_t JumpBack1;
    extern float dmgVal;
        
    // Infinite Ammo
    extern bool ammo_Flag;
    extern uintptr_t JumpBack2;
    extern uintptr_t conditionaljumpA;
        
    // Wanted Level
    extern bool wanted_Flag;
    extern uintptr_t JumpBack3;

    // get Waypoints
    //extern bool waypoint_Flag;
    extern uintptr_t waypointBase;
    extern uintptr_t JumpBack4;

    // Freeze Mission Timer
    extern bool timer1_Flag;
    extern uintptr_t JumpBack5;
    
    // Free Mouse Cursor
    extern bool ShowMenu;
    extern uintptr_t JumpBack6;

    // Freeze Rotation (top of function) hook
    extern bool vFly_Flag;
    extern bool controllerVehicleFlyActive;
    extern uintptr_t JumpBack7;

    // Main Thread
    extern uintptr_t JumpBack8;

    // Pickup Coords (Hidden packages, rampage, bribes etc.)
    //extern bool Pickup_Flag;
    extern uintptr_t JumpBack9;
    extern uintptr_t HiddenPackage_Coords;
    extern uintptr_t Rampage_Coords;
    extern uintptr_t moduleAddressA;
    extern uintptr_t moduleAddressB;

    void Shutdown(); // declare prototype here because Shutdown function is located under Endscene one

    void Godmode(); // Declare the Godmode ASM function
    void OneHitKill();
    void InfiniteAmmo();
    void wanted1();
    void Repair_Car();
    void Waypoints();
    void MissionTimer();
    void FreeCursor();
    void VehicleFlyRotation();
    void MainThread3();
    void OrderStuff();
    void PickupCoords();
}







