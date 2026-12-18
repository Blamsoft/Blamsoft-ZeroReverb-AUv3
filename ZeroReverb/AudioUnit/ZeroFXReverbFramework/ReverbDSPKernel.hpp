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
#import "ReverbPresets.hpp"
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
        // Ramp goals are the parameter values. reset() must not put them back
        // to the Faust defaults or retune the delays at 44100 when the host
        // is running at another rate.
        state->reset((int)sampleRate,
                     timeMidRamper.goal(),
                     timeLowRamper.goal(),
                     crossoverRamper.goal(),
                     dampingRamper.goal() / 1000.0f,
                     delayRamper.goal() / 1000.0f,
                     mixRamper.goal() / 100.0f);
        exceededMaximumFrames = false;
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
        if (!prepareRender(frameCount)) {
            return;
        }
        renderRange(frameCount, bufferOffset);
	}

    void processWithEvents(AudioTimeStamp const *timestamp, AUAudioFrameCount frameCount, AURenderEvent const *events) {
        if (!prepareRender(frameCount)) {
            return;
        }
        // The base implementation splits at each parameter event. Splits are
        // not multiples of 64, and the DSP reads one sample at a time, so an
        // odd split must not drop, repeat, or read past the block.
        DSPKernel::processWithEvents(timestamp, frameCount, events);
    }

    struct ParameterState {
        float timeMid;
        float timeLow;
        float crossover;
        float damping;
        float delay;
        float mix;
        int presetNumber;
    };

    ParameterState captureParameterState() const {
        ParameterState captured;
        captured.timeMid = timeMidRamper.goal();
        captured.timeLow = timeLowRamper.goal();
        captured.crossover = crossoverRamper.goal();
        captured.damping = dampingRamper.goal();
        captured.delay = delayRamper.goal();
        captured.mix = mixRamper.goal();
        captured.presetNumber = selectedPresetNumber;
        return captured;
    }

    void restoreParameterState(const ParameterState &captured) {
        setParameter(ReverbParamTimeMid, captured.timeMid);
        setParameter(ReverbParamTimeLow, captured.timeLow);
        setParameter(ReverbParamCrossover, captured.crossover);
        setParameter(ReverbParamDamping, captured.damping);
        setParameter(ReverbParamDelay, captured.delay);
        setParameter(ReverbParamMix, captured.mix);
        selectedPresetNumber = captured.presetNumber;
    }

    bool applyFactoryPreset(int number) {
        const ReverbFactoryPreset *preset = reverbFactoryPresetWithNumber(number);
        if (!preset) {
            return false;
        }
        setParameter(ReverbParamTimeMid, preset->timeMid);
        setParameter(ReverbParamTimeLow, preset->timeLow);
        setParameter(ReverbParamCrossover, preset->crossover);
        setParameter(ReverbParamDamping, preset->damping);
        setParameter(ReverbParamDelay, preset->delay);
        setParameter(ReverbParamMix, preset->mix);
        selectedPresetNumber = number;
        return true;
    }

private:
    bool prepareRender(AUAudioFrameCount frameCount) {
        if (inBufferListPtr == nullptr || outBufferListPtr == nullptr || frameCount > maximumFramesToRender) {
            exceededMaximumFrames = true;
            return false;
        }
        exceededMaximumFrames = false;
        return true;
    }

    void renderRange(AUAudioFrameCount frameCount, AUAudioFrameCount bufferOffset) {
        float *inL = (float *)inBufferListPtr->mBuffers[0].mData + bufferOffset;
        float *inR = inL;
        if (inBufferListPtr->mNumberBuffers > 1 && inBufferListPtr->mBuffers[1].mData != nullptr) {
            inR = (float *)inBufferListPtr->mBuffers[1].mData + bufferOffset;
        }
        float *outL = (float *)outBufferListPtr->mBuffers[0].mData + bufferOffset;
        float *outR = outL;
        bool stereoOut = false;
        if (outBufferListPtr->mNumberBuffers > 1 && outBufferListPtr->mBuffers[1].mData != nullptr) {
            outR = (float *)outBufferListPtr->mBuffers[1].mData + bufferOffset;
            stereoOut = true;
        }

        // One sample at a time. The 64-sample divider inside the reverb only
        // refreshes the expensive coefficient cache; it is not a render quanta,
        // so a 1-sample or 37-sample block consumes exactly that many inputs.
        for (AUAudioFrameCount frameIndex = 0; frameIndex < frameCount; ++frameIndex) {
            double timeMid = double(timeMidRamper.getStep());
            double timeLow = double(timeLowRamper.getStep());
            double crossover = double(crossoverRamper.getStep());
            double damping = double(dampingRamper.getStep());
            double delay = double(delayRamper.getStep());
            double mix = double(mixRamper.getStep());

            properties->reverb_time_mid_value = timeMid;
            properties->reverb_time_low_value = timeLow;
            properties->reverb_crossover_value = crossover;
            properties->reverb_damping_value = damping / 1000.0;
            properties->reverb_delay_value = delay / 1000.0;
            properties->reverb_mix_filtered = mix / 100.0;

            float samples[2];
            samples[0] = inL[frameIndex];
            samples[1] = inR[frameIndex];
            state->tick(sampleRate, samples);
            outL[frameIndex] = samples[0];
            if (stereoOut) {
                outR[frameIndex] = samples[1];
            }
        }
    }

public:
	
    // MARK: Member Variables

private:
    data_t *properties;
	reverb_t *state;
	
	float sampleRate = 44100.0;
	float nyquist = 0.5 * sampleRate;
	float inverseNyquist = 1.0 / nyquist;
	
	AudioBufferList* inBufferListPtr = nullptr;
	AudioBufferList* outBufferListPtr = nullptr;
    bool exceededMaximumFrames = false;
    int selectedPresetNumber = -1;

public:
    AUAudioFrameCount maximumFramesToRender = 512;

	// Parameters.
    ParameterRamper timeMidRamper = 0.0;
    ParameterRamper timeLowRamper = 0.0;
    ParameterRamper crossoverRamper = 0.0;
    ParameterRamper dampingRamper = 0.0;
    ParameterRamper delayRamper = 0.0;
    ParameterRamper mixRamper = 0.0;

#ifdef KERNEL_TEST
    int testSamplingFrequency() const { return state->samplingFrequency(); }
    float testStateEnergy() const { return state->stateEnergy(); }
    int testSilenceCounter() const { return state->silenceCounter(); }
    int testUpdateCounter() const { return state->updateCounter(); }
    float testDryWet() const { return state->dryWet(); }
    float testSmootherCoeff() const { return state->smootherCoeff(); }
    bool testCoefficientsFinite() const { return state->coefficientsFinite(); }
    bool testExceeded() const { return exceededMaximumFrames; }
#endif
};

#endif /* FilterDSPKernel_hpp */
