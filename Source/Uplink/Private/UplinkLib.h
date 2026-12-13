// The native library's header, as this plugin includes it.
#pragma once

#ifndef UPLINK_HAS_LIBRARY
#define UPLINK_HAS_LIBRARY 0
#endif

// The stand-in (UplinkStubs.cpp) and a statically linked library (iOS, Android) define the functions here: no dllimport.
#if !UPLINK_HAS_LIBRARY || PLATFORM_IOS || PLATFORM_ANDROID
#define UPLINK_API
#endif

#include "uplink.h"
