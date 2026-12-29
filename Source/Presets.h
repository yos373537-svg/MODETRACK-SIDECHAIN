#pragma once
#include "DSP/Curve.h"

namespace mt {

struct Preset
{
    const char* category; const char* name;
    float mix, attack, release, slope, freq, threshold;
    int ratio;            // 0 = 1/1, 1 = 1/2, 2 = 1/4
    bool split, high;
    const char* curve;    // "x,y x,y ..."
};

// Factory presets never change the trigger mode: that depends on the user's routing.
inline const Preset factoryPresets[] = {
 {"Classic Sidechain","Classic Pump",    75, 0.1f,250,50,120,-24,1,true ,false,"0,1 0.5,0.17 1,1"},
 {"Classic Sidechain","Soft Pump",       50, 5   ,180,50,150,-24,2,false,false,"0,0.35 0.3,0.75 0.7,1 1,1"},
 {"Classic Sidechain","Deep Pump",      100, 1   ,200,60,150,-26,2,false,false,"0,0 0.25,0.15 0.8,1 1,1"},
 {"Classic Sidechain","Gentle Ducking",  35,10   ,300,40,200,-24,2,false,false,"0,0.4 0.5,1 1,1"},
 {"Classic Sidechain","Smooth Release",  70, 2   ,450,45,150,-24,2,false,false,"0,0.1 0.9,1 1,1"},
 {"Electronic","EDM Pump",               90, 0.5f, 90,65,150,-24,2,false,false,"0,0 0.2,0.1 0.65,1 1,1"},
 {"Electronic","Festival Pump",         100, 0.2f, 70,80,150,-22,2,false,false,"0,0 0.4,0.05 0.75,1 1,1"},
 {"Electronic","House Groove",           75, 1   ,120,50,180,-24,2,false,false,"0,0.1 0.45,0.85 0.55,0.75 0.85,1 1,1"},
 {"Electronic","Techno Movement",        60, 0.5f, 80,55,250,-24,2,true ,true ,"0,0.2 0.5,1 0.75,0.6 1,1"},
 {"Electronic","Trance Sidechain",       95, 0.5f,110,35,200,-24,2,false,false,"0,0 0.1,0 0.55,0.9 1,1"},
 {"Hip Hop / Trap","Trap Bounce",        70, 1   ,140,55,150,-20,1,true ,false,"0,0 0.2,0.8 0.3,0.5 0.5,1 1,1"},
 {"Hip Hop / Trap","808 Separation",     95, 0.5f,160,50,100,-22,2,true ,false,"0,0 0.3,0.05 0.65,1 1,1"},
 {"Hip Hop / Trap","Kick Control",       85, 0.1f, 60,70,130,-18,2,true ,false,"0,0 0.2,0.2 0.45,1 1,1"},
 {"Hip Hop / Trap","Deep Bass Ducking", 100, 0.5f,220,55, 90,-24,1,true ,false,"0,0 0.25,0 0.7,1 1,1"},
 {"Hip Hop / Trap","Urban Groove",       65, 2   ,150,45,220,-22,1,true ,false,"0,0.15 0.35,0.9 0.5,0.4 0.75,1 1,1"},
 {"Reggaeton / Dembow","Reggaeton Bounce",80,0.5f,90,55,140,-22,2,true ,false,"0,0 0.4,1 0.74,1 0.75,0.35 1,1"},
 {"Reggaeton / Dembow","Dembow Groove",  75, 0.5f, 70,50,160,-22,2,false,false,"0,0.1 0.3,1 0.74,1 0.76,0.2 1,1"},
 {"Reggaeton / Dembow","Latin Pump",     85, 1   ,130,60,150,-24,2,false,false,"0,0.05 0.35,0.6 0.7,1 1,1"},
 {"Reggaeton / Dembow","Kick & Bass Separation",100,0.2f,80,65,110,-20,2,true,false,"0,0 0.3,0 0.55,1 1,1"},
 {"Reggaeton / Dembow","Smooth Latin Sidechain",60,4,250,40,160,-24,2,true,false,"0,0.25 0.6,1 1,1"},
 {"Creative","Rhythmic Movement",        80, 1   , 50,55,300,-24,0,false,false,"0,0 0.12,1 0.25,0.2 0.37,1 0.5,0 0.62,1 0.75,0.3 0.87,1 1,1"},
 {"Creative","Experimental",             90, 0.5f, 30,20,800,-24,0,true ,true ,"0,1 0.1,0 0.3,0.9 0.35,0.1 0.6,0.7 0.65,0 0.8,1 1,0.4"},
 {"Creative","Extreme Pump",            100, 0.1f, 40,100,150,-28,2,false,false,"0,0 0.55,0 0.85,1 1,1"},
 {"Creative","Custom Curve",             75, 1   ,100,50,120,-24,2,false,false,"0,0 1,1"},
};
inline constexpr int numFactoryPresets = (int) (sizeof (factoryPresets) / sizeof (Preset));

} // namespace mt
