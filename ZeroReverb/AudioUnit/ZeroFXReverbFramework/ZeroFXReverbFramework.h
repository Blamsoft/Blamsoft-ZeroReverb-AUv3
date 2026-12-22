/*
	Copyright (C) 2015 Apple Inc. All Rights Reserved.
	See LICENSE.txt for this sample’s licensing information
	
	Abstract:
	Header for the embedded ZeroFXReverbFramework.
*/

#if TARGET_OS_IPHONE
@import UIKit;
#else
@import Foundation;
#endif

//! Project version number for ZeroFXReverbFramework.
FOUNDATION_EXPORT double ZeroFXReverbFramework_VersionNumber;

//! Project version string for ZeroFXReverbFramework.
FOUNDATION_EXPORT const unsigned char ZeroFXReverbFramework_VersionString[];

// In this header, you should import all the public headers of your framework using statements like #import <ZeroFXReverbFramework/PublicHeader.h>
#import <ZeroFXReverbFramework/ReverbAU.h>

@class FilterDemoViewController;
