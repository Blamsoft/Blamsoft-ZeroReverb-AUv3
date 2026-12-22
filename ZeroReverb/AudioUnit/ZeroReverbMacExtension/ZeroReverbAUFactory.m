#import <CoreAudioKit/CoreAudioKit.h>
#import "ReverbAU.h"

// The extension's principal class. The system asks it for the audio unit.
// The DSP class is the shared AUv3FilterDemo.
@interface ZeroReverbMacExtensionPrincipal : AUViewController <AUAudioUnitFactory>
@end

@implementation ZeroReverbMacExtensionPrincipal

- (AUAudioUnit *)createAudioUnitWithComponentDescription:(AudioComponentDescription)desc error:(NSError **)error {
    return [[AUv3FilterDemo alloc] initWithComponentDescription:desc error:error];
}

@end
