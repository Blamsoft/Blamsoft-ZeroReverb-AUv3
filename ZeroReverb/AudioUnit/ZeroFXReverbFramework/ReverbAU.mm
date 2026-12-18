/*
	Copyright (C) 2015 Apple Inc. All Rights Reserved.
	See LICENSE.txt for this sample’s licensing information
	
	Abstract:
	An AUAudioUnit subclass. Illustrates parameter management and rendering, including in-place processing and buffer management.
*/

#import "ReverbAU.h"
#import <AVFoundation/AVFoundation.h>
#import "ReverbDSPKernel.hpp"
#import "BufferedAudioBus.hpp"

@interface AUv3FilterDemo ()

@property AUAudioUnitBus *outputBus;
@property AUAudioUnitBusArray *inputBusArray;
@property AUAudioUnitBusArray *outputBusArray;

@property (nonatomic, readwrite) AUParameterTree *parameterTree;

@end


static NSString * const kZRParametersKey = @"zr.parameters";
static NSString * const kZRPresetKey = @"zr.presetNumber";
static NSString * const kZRVersionKey = @"zr.version";

@implementation AUv3FilterDemo {
	// C++ members need to be ivars; they would be copied on access if they were properties.
    ReverbDSPKernel _kernel;

    BufferedInputBus _inputBus;
    NSArray<AUAudioUnitPreset *> *_factoryPresets;
    AUAudioUnitPreset *_currentPreset;
    BOOL _restoringState;
}
@synthesize parameterTree = _parameterTree;

- (instancetype)initWithComponentDescription:(AudioComponentDescription)componentDescription options:(AudioComponentInstantiationOptions)options error:(NSError **)outError {
    self = [super initWithComponentDescription:componentDescription options:options error:outError];

    if (self == nil) {
    	return nil;
    }
	
	// Initialize a default format for the busses.
    AVAudioFormat *defaultFormat = [[AVAudioFormat alloc] initStandardFormatWithSampleRate:44100. channels:2];

	// Create a DSP kernel to handle the signal processing.
	_kernel.init(defaultFormat.channelCount, defaultFormat.sampleRate);
    
    // Create AUParameters
    AUParameter *timeMidParam = [AUParameterTree createParameterWithIdentifier:@"timemid"
                                                                      name:@"Mid Time"
                                                                    address:ReverbParamTimeMid
                                                                        min:1.0
                                                                        max:42.0
                                                                       unit:kAudioUnitParameterUnit_Seconds
                                                                   unitName:nil
                                                                      flags:0 | kAudioUnitParameterFlag_IsReadable | kAudioUnitParameterFlag_IsWritable
                                                               valueStrings:nil
                                                        dependentParameters:nil];
    AUParameter *timeLowParam = [AUParameterTree createParameterWithIdentifier:@"timelow"
                                                                      name:@"Low Time"
                                                                   address:ReverbParamTimeLow
                                                                       min:1.0
                                                                       max:42.0
                                                                      unit:kAudioUnitParameterUnit_Seconds
                                                                  unitName:nil
                                                                     flags:0 | kAudioUnitParameterFlag_IsReadable | kAudioUnitParameterFlag_IsWritable
                                                              valueStrings:nil
                                                       dependentParameters:nil];
    AUParameter *crossoverParam = [AUParameterTree createParameterWithIdentifier:@"crossover"
                                                                      name:@"Low-Mid Crossover"
                                                                   address:ReverbParamCrossover
                                                                       min:50.0
                                                                       max:1000.0
                                                                      unit:kAudioUnitParameterUnit_Hertz
                                                                  unitName:nil
                                                                     flags:0 | kAudioUnitParameterFlag_IsReadable | kAudioUnitParameterFlag_IsWritable
                                                              valueStrings:nil
                                                       dependentParameters:nil];
    AUParameter *dampingParam = [AUParameterTree createParameterWithIdentifier:@"damping"
                                                                      name:@"Damping"
                                                                   address:ReverbParamDamping
                                                                       min:1.5e3
                                                                       max:22e3
                                                                      unit:kAudioUnitParameterUnit_Hertz
                                                                  unitName:nil
                                                                     flags:0 | kAudioUnitParameterFlag_IsReadable | kAudioUnitParameterFlag_IsWritable
                                                              valueStrings:nil
                                                       dependentParameters:nil];
    AUParameter *delayParam = [AUParameterTree createParameterWithIdentifier:@"delay"
                                                                           name:@"Input Delay"
                                                                        address:ReverbParamDelay
                                                                           min:0.0
                                                                           max:250.0
                                                                          unit:kAudioUnitParameterUnit_Milliseconds
                                                                      unitName:nil
                                                                         flags:0 | kAudioUnitParameterFlag_IsReadable | kAudioUnitParameterFlag_IsWritable
                                                                  valueStrings:nil
                                                           dependentParameters:nil];
    AUParameter *mixParam = [AUParameterTree createParameterWithIdentifier:@"mix"
                                                                      name:@"Mix"
                                                                   address:ReverbParamMix
                                                                       min:0.0
                                                                       max:100.0
                                                                      unit:kAudioUnitParameterUnit_Percent
                                                                  unitName:nil
                                                                     flags:0 | kAudioUnitParameterFlag_IsReadable | kAudioUnitParameterFlag_IsWritable
                                                              valueStrings:nil
                                                       dependentParameters:nil];
    
	
	// Initialize the parameter values.
    timeMidParam.value = 6.5;
    timeLowParam.value = 6.5;
    crossoverParam.value = 250;
    dampingParam.value = 5.7e3;
    delayParam.value = 50;
    mixParam.value = 20.0;
    _kernel.setParameter(ReverbParamTimeMid, timeMidParam.value);
    _kernel.setParameter(ReverbParamTimeLow, timeLowParam.value);
    _kernel.setParameter(ReverbParamCrossover, crossoverParam.value);
    _kernel.setParameter(ReverbParamDamping, dampingParam.value);
    _kernel.setParameter(ReverbParamDelay, delayParam.value);
    _kernel.setParameter(ReverbParamMix, mixParam.value);
	
	// Create the parameter tree.
    _parameterTree = [AUParameterTree createTreeWithChildren:@[
       timeMidParam,
       timeLowParam,
       crossoverParam,
       dampingParam,
       delayParam,
       mixParam,
	]];

	// Create the input and output busses.
	_inputBus.init(defaultFormat, 8);
    _outputBus = [[AUAudioUnitBus alloc] initWithFormat:defaultFormat error:nil];

	// Create the input and output bus arrays.
	_inputBusArray  = [[AUAudioUnitBusArray alloc] initWithAudioUnit:self busType:AUAudioUnitBusTypeInput  busses: @[_inputBus.bus]];
	_outputBusArray = [[AUAudioUnitBusArray alloc] initWithAudioUnit:self busType:AUAudioUnitBusTypeOutput busses: @[_outputBus]];

	// Make a local pointer to the kernel to avoid capturing self.
	__block ReverbDSPKernel *filterKernel = &_kernel;

	// implementorValueObserver is called when a parameter changes value.
	_parameterTree.implementorValueObserver = ^(AUParameter *param, AUValue value) {
		filterKernel->setParameter(param.address, value);
	};
	
	// implementorValueProvider is called when the value needs to be refreshed.
	_parameterTree.implementorValueProvider = ^(AUParameter *param) {
		return filterKernel->getParameter(param.address);
	};
	
	// A function to provide string representations of parameter values.
	_parameterTree.implementorStringFromValueCallback = ^(AUParameter *param, const AUValue *__nullable valuePtr) {
		AUValue value = valuePtr == nil ? param.value : *valuePtr;
	
		//switch (param.address) {
		return [NSString stringWithFormat:@"%.2f", value];
        //}
	};

	self.maximumFramesToRender = 512;
    _kernel.maximumFramesToRender = self.maximumFramesToRender;
	
	return self;
}

// Parameter-tree restore reads values through implementorValueProvider, which
// returns the kernel. On a fresh load the kernel still has the factory
// defaults, so writing those values back erases the document GarageBand just
// restored. Snapshots below are the kernel goals captured at save time, and
// restore writes them with setValue: (the observer updates the kernel) instead
// of reading param.value.

- (NSDictionary<NSString *, NSNumber *> *)zr_parameterSnapshot {
    NSMutableDictionary<NSString *, NSNumber *> *snapshot = [NSMutableDictionary dictionary];
    for (AUParameter *param in _parameterTree.allParameters) {
        snapshot[param.identifier] = @(_kernel.getParameter(param.address));
    }
    return snapshot;
}

- (void)zr_applySnapshot:(NSDictionary *)snapshot {
    for (AUParameter *param in _parameterTree.allParameters) {
        id value = snapshot[param.identifier];
        if ([value isKindOfClass:[NSNumber class]]) {
            param.value = [(NSNumber *)value floatValue];
        }
    }
}

- (void)zr_syncKernelFromStoredValues {
    AUImplementorValueProvider provider = _parameterTree.implementorValueProvider;
    _parameterTree.implementorValueProvider = nil;
    for (AUParameter *param in _parameterTree.allParameters) {
        [param setValue:param.value];
    }
    _parameterTree.implementorValueProvider = provider;
}

- (AUAudioUnitPreset *)zr_cachedPresetNumber:(NSInteger)number {
    for (AUAudioUnitPreset *preset in self.factoryPresets) {
        if (preset.number == number) {
            return preset;
        }
    }
    return nil;
}

- (void)zr_applyFactoryPresetNumber:(NSInteger)number {
    const ReverbFactoryPreset *preset = reverbFactoryPresetWithNumber((int)number);
    if (preset == nullptr) {
        return;
    }
    for (AUParameter *param in _parameterTree.allParameters) {
        float value = 0;
        if ([param.identifier isEqualToString:@"timemid"]) value = preset->timeMid;
        else if ([param.identifier isEqualToString:@"timelow"]) value = preset->timeLow;
        else if ([param.identifier isEqualToString:@"crossover"]) value = preset->crossover;
        else if ([param.identifier isEqualToString:@"damping"]) value = preset->damping;
        else if ([param.identifier isEqualToString:@"delay"]) value = preset->delay;
        else if ([param.identifier isEqualToString:@"mix"]) value = preset->mix;
        else continue;
        param.value = value;
    }
    _kernel.applyFactoryPreset((int)number);
}

- (NSMutableDictionary<NSString *, id> *)zr_annotatedState:(NSDictionary<NSString *, id> *)state {
    NSMutableDictionary<NSString *, id> *annotated = state ? [state mutableCopy] : [NSMutableDictionary dictionary];
    annotated[kZRParametersKey] = [self zr_parameterSnapshot];
    annotated[kZRVersionKey] = @1;
    if (_currentPreset) {
        annotated[kZRPresetKey] = @(_currentPreset.number);
    } else {
        [annotated removeObjectForKey:kZRPresetKey];
    }
    return annotated;
}

- (void)zr_restoreState:(NSDictionary<NSString *, id> *)fullState document:(BOOL)document {
    if (_restoringState) {
        if (document) {
            [super setFullStateForDocument:fullState];
        } else {
            [super setFullState:fullState];
        }
        return;
    }
    _restoringState = YES;
    id snapshot = fullState[kZRParametersKey];
    id presetNumber = fullState[kZRPresetKey];
    if (document) {
        [super setFullStateForDocument:fullState];
    } else {
        [super setFullState:fullState];
    }
    if ([snapshot isKindOfClass:[NSDictionary class]]) {
        [self zr_applySnapshot:snapshot];
    } else {
        // Documents saved by 1.2.0 have only the parameter-tree archive.
        [self zr_syncKernelFromStoredValues];
    }
    if ([presetNumber isKindOfClass:[NSNumber class]]) {
        _currentPreset = [self zr_cachedPresetNumber:[(NSNumber *)presetNumber integerValue]];
    }
    _restoringState = NO;
}

#pragma mark - AUAudioUnit Overrides

- (NSDictionary<NSString *,id> *)fullState {
    return [self zr_annotatedState:[super fullState]];
}

- (NSDictionary<NSString *,id> *)fullStateForDocument {
    // GarageBand saves the song with this property, then restores it on reopen.
    return [self zr_annotatedState:[super fullStateForDocument]];
}

- (void)setFullState:(NSDictionary<NSString *,id> *)fullState {
    [self zr_restoreState:fullState document:NO];
}

- (void)setFullStateForDocument:(NSDictionary<NSString *,id> *)fullStateForDocument {
    [self zr_restoreState:fullStateForDocument document:YES];
}

- (NSArray<AUAudioUnitPreset *> *)factoryPresets {
    // Allocate the preset objects once. A new array on every call gives hosts
    // a different object for the same number, and GarageBand then treats the
    // saved preset as missing and loads the defaults.
    if (_factoryPresets == nil) {
        int count = 0;
        const ReverbFactoryPreset *presets = reverbFactoryPresets(&count);
        NSMutableArray<AUAudioUnitPreset *> *cached = [NSMutableArray arrayWithCapacity:(NSUInteger)count];
        for (int i = 0; i < count; ++i) {
            AUAudioUnitPreset *preset = [[AUAudioUnitPreset alloc] init];
            preset.number = presets[i].number;
            preset.name = [NSString stringWithUTF8String:presets[i].name];
            [cached addObject:preset];
        }
        _factoryPresets = cached;
    }
    return _factoryPresets;
}

- (AUAudioUnitPreset *)currentPreset {
    return _currentPreset;
}

- (void)setCurrentPreset:(AUAudioUnitPreset *)currentPreset {
    if (currentPreset == nil) {
        _currentPreset = nil;
        return;
    }
    AUAudioUnitPreset *cached = [self zr_cachedPresetNumber:currentPreset.number];
    if (cached == nil) {
        return;
    }
    BOOL samePreset = (_currentPreset != nil && _currentPreset.number == cached.number);
    _currentPreset = cached;
    // State restore and a host re-selecting the preset we just restored must
    // not stomp the parameter snapshot with the factory preset values.
    if (_restoringState || samePreset) {
        return;
    }
    [self zr_applyFactoryPresetNumber:cached.number];
}

- (BOOL)supportsUserPresets {
    return NO;
}

- (AUAudioUnitBusArray *)inputBusses {
    return _inputBusArray;
}

- (AUAudioUnitBusArray *)outputBusses {
    return _outputBusArray;
}

- (NSArray<NSNumber *> *)channelCapabilities {
    // Stereo in, stereo out. The DSP reads a left and a right buffer.
    return @[@2, @2];
}

- (BOOL)allocateRenderResourcesAndReturnError:(NSError **)outError {
	if (![super allocateRenderResourcesAndReturnError:outError]) {
		return NO;
	}
	
    if (self.outputBus.format.channelCount != _inputBus.bus.format.channelCount) {
        if (outError) {
            *outError = [NSError errorWithDomain:NSOSStatusErrorDomain code:kAudioUnitErr_FailedInitialization userInfo:nil];
        }
        // Notify superclass that initialization was not successful
        self.renderResourcesAllocated = NO;
        
        return NO;
    }
	
	_inputBus.allocateRenderResources(self.maximumFramesToRender);
	
	_kernel.maximumFramesToRender = self.maximumFramesToRender;
	_kernel.init(self.outputBus.format.channelCount, self.outputBus.format.sampleRate);
	_kernel.reset();
	
	/*	
		While rendering, we want to schedule all parameter changes. Setting them 
        off the render thread is not thread safe.
	*/
    
    // BUG in scheduleParameterBlock
	//__block AUScheduleParameterBlock scheduleParameter = self.scheduleParameterBlock;
	
	// Ramp over 20 milliseconds.
	//__block AUAudioFrameCount rampTime = AUAudioFrameCount(0.02 * self.outputBus.format.sampleRate);
	
	//self.parameterTree.implementorValueObserver = ^(AUParameter *param, AUValue value) {
	//	scheduleParameter(AUEventSampleTimeImmediate, rampTime, param.address, value);
	//};
	
	return YES;
}
	
- (void)deallocateRenderResources {
	[super deallocateRenderResources];
	
	_inputBus.deallocateRenderResources();
	
	// Make a local pointer to the kernel to avoid capturing self.
	__block ReverbDSPKernel *filterKernel = &_kernel;

	// Go back to setting parameters instead of scheduling them.
	self.parameterTree.implementorValueObserver = ^(AUParameter *param, AUValue value) {
		filterKernel->setParameter(param.address, value);
	};
}
	
- (AUInternalRenderBlock)internalRenderBlock {
	/*
		Capture in locals to avoid ObjC member lookups. If "self" is captured in
        render, we're doing it wrong.
	*/
	__block ReverbDSPKernel *state = &_kernel;
	__block BufferedInputBus *input = &_inputBus;
    
    return ^AUAudioUnitStatus(
			 AudioUnitRenderActionFlags *actionFlags,
			 const AudioTimeStamp       *timestamp,
			 AVAudioFrameCount           frameCount,
			 NSInteger                   outputBusNumber,
			 AudioBufferList            *outputData,
			 const AURenderEvent        *realtimeEventListHead,
			 AURenderPullInputBlock      pullInputBlock) {
		if (frameCount > state->maximumFramesToRender) {
			return kAudioUnitErr_TooManyFramesToProcess;
		}

		AudioUnitRenderActionFlags pullFlags = 0;

		AUAudioUnitStatus err = input->pullInput(&pullFlags, timestamp, frameCount, 0, pullInputBlock);
		
        if (err != 0) {
			return err;
		}
		
		AudioBufferList *inAudioBufferList = input->mutableAudioBufferList;
		
		/* 
			If the caller passed non-nil output pointers, use those. Otherwise,     
            process in-place in the input buffer. If your algorithm cannot process 
            in-place, then you will need to preallocate an output buffer and use 
            it here.
		*/
		AudioBufferList *outAudioBufferList = outputData;
		if (outAudioBufferList->mBuffers[0].mData == nullptr) {
			for (UInt32 i = 0; i < outAudioBufferList->mNumberBuffers; ++i) {
				outAudioBufferList->mBuffers[i].mData = inAudioBufferList->mBuffers[i].mData;
			}
		}
		
		state->setBuffers(inAudioBufferList, outAudioBufferList);
		state->processWithEvents(timestamp, frameCount, realtimeEventListHead);

		return noErr;
	};
}
@end


