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


@implementation AUv3FilterDemo {
	// C++ members need to be ivars; they would be copied on access if they were properties.
    ReverbDSPKernel _kernel;

    BufferedInputBus _inputBus;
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
	
	return self;
}

#pragma mark - AUAudioUnit Overrides

- (void)setFullState:(NSDictionary<NSString *,id> *)fullState {
    [super setFullState:fullState];
    for (AUParameter *param in _parameterTree.allParameters) {
        [param setValue:param.value];
    }
}

- (void)setFullStateForDocument:(NSDictionary<NSString *,id> *)fullStateForDocument {
    [super setFullStateForDocument:fullStateForDocument];
}

- (AUAudioUnitBusArray *)inputBusses {
    return _inputBusArray;
}

- (AUAudioUnitBusArray *)outputBusses {
    return _outputBusArray;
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


