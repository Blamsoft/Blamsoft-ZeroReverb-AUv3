/*
	<samplecode>
		<abstract>
			A DSPKernel subclass implementing the realtime signal processing portion of the FilterDemo audio unit.
		</abstract>
	</samplecode>
*/

#ifndef FilterDSPKernel_hpp
#define FilterDSPKernel_hpp

#import "Reverb.h"
#import "DSPKernel.hpp"
#import "ParameterRamper.hpp"

static inline float convertBadValuesToZero(float x) {
	/*
		Eliminate denormals, not-a-numbers, and infinities.
		Denormals will fail the first test (absx > 1e-15), infinities will fail 
        the second test (absx < 1e15), and NaNs will fail both tests. Zero will
        also fail both tests, but since it will get set to zero that is OK.
	*/
		
	float absx = fabs(x);

    if (absx > 1e-15 && absx < 1e15) {
		return x;
	}

    return 0.0;
}

enum {
    ReverbParamTimeMid = 0,
    ReverbParamTimeLow,
    ReverbParamCrossover,
    ReverbParamDamping,
    ReverbParamDelay,
    ReverbParamMix,
};

static inline double squared(double x) {
    return x * x;
}

/*
	FilterDSPKernel
	Performs our filter signal processing.
	As a non-ObjC class, this is safe to use from render thread.
*/
class ReverbDSPKernel : public DSPKernel {
public:
    // MARK: Types
	struct FilterState {
		float x1 = 0.0;
		float x2 = 0.0;
		float y1 = 0.0;
		float y2 = 0.0;
		
		void clear() {
			x1 = 0.0;
			x2 = 0.0;
			y1 = 0.0;
			y2 = 0.0;
		}

		void convertBadStateValuesToZero() {
			/*
				These filters work by feedback. If an infinity or NaN should come 
                into the filter input, the feedback variables can become infinity 
                or NaN which will cause the filter to stop operating. This function
                clears out any bad numbers in the feedback variables.
			*/
			x1 = convertBadValuesToZero(x1);
			x2 = convertBadValuesToZero(x2);
			y1 = convertBadValuesToZero(y1);
			y2 = convertBadValuesToZero(y2);
		}
	};
	
    // MARK: Member Functions

    ReverbDSPKernel() {
        properties = new data_t();
        state = new reverb_t(properties);
    }

    ~ReverbDSPKernel() {
        delete properties;
        delete state;
    }
	
	void init(int channelCount, double inSampleRate) {
		sampleRate = float(inSampleRate);
		nyquist = 0.5 * sampleRate;
		inverseNyquist = 1.0 / nyquist;
	}
	
	void reset() {
        state->reset();
	}
	
	void setParameter(AUParameterAddress address, AUValue value) {
        switch (address) {
            case ReverbParamTimeMid:
                timeMidRamper.set(clamp(value, 1.0f, 42.0f));
                break;
            case ReverbParamTimeLow:
                timeLowRamper.set(clamp(value, 1.0f, 42.0f));
                break;
            case ReverbParamCrossover:
                crossoverRamper.set(clamp(value, 50.0f, 1000.0f));
                break;
            case ReverbParamDamping:
                dampingRamper.set(clamp(value, 1.5e3f, 22e3f));
                break;
            case ReverbParamDelay:
                delayRamper.set(clamp(value, 0.0f, 250.0f));
                break;
            case ReverbParamMix:
                mixRamper.set(clamp(value, 0.0f, 100.0f));
                break;
        }
	}

	AUValue getParameter(AUParameterAddress address) {
        // Return the goal. It is not thread safe to return the ramping value.
        switch (address) {
            case ReverbParamTimeMid:
                return timeMidRamper.goal();
            case ReverbParamTimeLow:
                return timeLowRamper.goal();
            case ReverbParamCrossover:
                return crossoverRamper.goal();
            case ReverbParamDamping:
                return dampingRamper.goal();
            case ReverbParamDelay:
                return delayRamper.goal();
            case ReverbParamMix:
                return mixRamper.goal();
				
			default: return 0.0f;
        }
	}

	void startRamp(AUParameterAddress address, AUValue value, AUAudioFrameCount duration) override {
        switch (address) {
            case ReverbParamTimeMid:
                timeMidRamper.startRamp(clamp(value, 1.0f, 42.0f), duration);
                break;
            case ReverbParamTimeLow:
                timeLowRamper.startRamp(clamp(value, 1.0f, 42.0f), duration);
                break;
            case ReverbParamCrossover:
                crossoverRamper.startRamp(clamp(value, 50.0f, 1000.0f), duration);
                break;
            case ReverbParamDamping:
                dampingRamper.startRamp(clamp(value, 1.5e3f, 22e3f), duration);
                break;
            case ReverbParamDelay:
                delayRamper.startRamp(clamp(value, 0.0f, 250.0f), duration);
                break;
            case ReverbParamMix:
                mixRamper.startRamp(clamp(value, 0.0f, 100.0f), duration);
                break;
		}
	}
	
	void setBuffers(AudioBufferList* inBufferList, AudioBufferList* outBufferList) {
		inBufferListPtr = inBufferList;
		outBufferListPtr = outBufferList;
	}
	
	void process(AUAudioFrameCount frameCount, AUAudioFrameCount bufferOffset) override {
        
        // For each sample.
		for (int frameIndex = 0; frameIndex < frameCount; ++frameIndex) {
            double timeMid = double(timeMidRamper.getStep());
            double timeLow = double(timeLowRamper.getStep());
            double crossover = double(crossoverRamper.getStep());
            double damping = double(dampingRamper.getStep());
            double delay = double(delayRamper.getStep());
            double mix = double(mixRamper.getStep());
            
            properties->reverb_time_mid_value = timeMid;
            properties->reverb_time_low_value = timeLow;
            properties->reverb_crossover_value = crossover;
            properties->reverb_damping_value = damping/1000;
            properties->reverb_delay_value = delay/1000;
            properties->reverb_mix_filtered = mix/100;

            int frameOffset = int(frameIndex + bufferOffset);
			
            float samples[2] = {0.0, 0.0};
			samples[0] = *((float*)inBufferListPtr->mBuffers[0].mData  + frameOffset);
            samples[1] = *((float*)inBufferListPtr->mBuffers[1].mData  + frameOffset);
            state->tick(sampleRate, samples);
            float* out_l = (float*)outBufferListPtr->mBuffers[0].mData + frameOffset;
            float* out_r = (float*)outBufferListPtr->mBuffers[1].mData + frameOffset;
            *out_l = samples[0];
            *out_r = samples[1];
		}
	}
	
    // MARK: Member Variables

private:
    data_t *properties;
	reverb_t *state;
	
	float sampleRate = 44100.0;
	float nyquist = 0.5 * sampleRate;
	float inverseNyquist = 1.0 / nyquist;
	
	AudioBufferList* inBufferListPtr = nullptr;
	AudioBufferList* outBufferListPtr = nullptr;

public:

	// Parameters.
    ParameterRamper timeMidRamper = 0.0;
    ParameterRamper timeLowRamper = 0.0;
    ParameterRamper crossoverRamper = 0.0;
    ParameterRamper dampingRamper = 0.0;
    ParameterRamper delayRamper = 0.0;
    ParameterRamper mixRamper = 0.0;
};

#endif /* FilterDSPKernel_hpp */
