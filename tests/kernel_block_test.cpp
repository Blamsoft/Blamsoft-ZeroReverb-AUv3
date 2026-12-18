// Host-free checks for Zero Reverb's render quanta, reset, and preset state.
//
// The reverb DSP runs one sample at a time. A 64-sample counter only refreshes
// the coefficient cache; it is not a render size. Hosts still pass odd block
// sizes and split a block on parameter events. These tests lock:
//   * odd and non-multiple-of-64 blocks match a 1-sample render
//   * a parameter event that splits a block matches applying that event by hand
//   * a render larger than maximumFramesToRender is rejected
//   * reset() clears delay state and keeps the host sample rate and parameters
//   * parameter snapshots round-trip, including across a sample-rate change
//   * factory presets are a stable cached table

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "ReverbDSPKernel.hpp"

static int g_fails = 0;

static void expect(bool ok, const char* msg) {
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", msg);
        g_fails++;
    }
}

static void setup(ReverbDSPKernel& k) {
    k.init(2, 44100.0);
    k.maximumFramesToRender = 512;
    k.setParameter(ReverbParamTimeMid, 6.5f);
    k.setParameter(ReverbParamTimeLow, 6.5f);
    k.setParameter(ReverbParamCrossover, 250.0f);
    k.setParameter(ReverbParamDamping, 5700.0f);
    k.setParameter(ReverbParamDelay, 50.0f);
    k.setParameter(ReverbParamMix, 20.0f);
}

static void makeInput(std::vector<float>& L, std::vector<float>& R, int n) {
    L.resize(n);
    R.resize(n);
    for (int i = 0; i < n; i++) {
        L[i] = 0.45f * std::sin(2.0 * 3.141592653589793 * 220.0 * i / 44100.0);
        R[i] = 0.30f * std::sin(2.0 * 3.141592653589793 * 330.0 * i / 44100.0);
        if (i % 64 == 0) {
            L[i] = 0.8f;
        }
    }
}

struct Stereo {
    std::vector<float> L, R;
};

static bool finiteStereo(const Stereo& s) {
    for (size_t i = 0; i < s.L.size(); i++) {
        if (!std::isfinite(s.L[i]) || !std::isfinite(s.R[i])) {
            return false;
        }
    }
    return true;
}

static Stereo renderBlocks(const std::vector<float>& inL, const std::vector<float>& inR,
                           const std::vector<int>& blocks, ReverbDSPKernel& k) {
    Stereo out;
    out.L.assign(inL.size(), -999.f);
    out.R.assign(inR.size(), -999.f);
    int pos = 0;
    for (int n : blocks) {
        AudioBufferList inSlice, outSlice;
        std::memset(&inSlice, 0, sizeof(inSlice));
        std::memset(&outSlice, 0, sizeof(outSlice));
        inSlice.mNumberBuffers = 2;
        inSlice.mBuffers[0].mNumberChannels = 1;
        inSlice.mBuffers[0].mData = const_cast<float*>(inL.data() + pos);
        inSlice.mBuffers[0].mDataByteSize = (UInt32)(n * sizeof(float));
        inSlice.mBuffers[1] = inSlice.mBuffers[0];
        inSlice.mBuffers[1].mData = const_cast<float*>(inR.data() + pos);
        outSlice.mNumberBuffers = 2;
        outSlice.mBuffers[0].mNumberChannels = 1;
        outSlice.mBuffers[0].mData = out.L.data() + pos;
        outSlice.mBuffers[0].mDataByteSize = (UInt32)(n * sizeof(float));
        outSlice.mBuffers[1] = outSlice.mBuffers[0];
        outSlice.mBuffers[1].mData = out.R.data() + pos;
        k.setBuffers(&inSlice, &outSlice);
        k.process((AUAudioFrameCount)n, 0);
        pos += n;
    }
    return out;
}

static std::vector<int> patternBlocks(int n, const int* pattern, int npat) {
    std::vector<int> blocks;
    int left = n;
    int i = 0;
    while (left > 0) {
        int take = pattern[i % npat];
        if (take > left) {
            take = left;
        }
        blocks.push_back(take);
        left -= take;
        i++;
    }
    return blocks;
}

static void checkIdentical(const Stereo& a, const Stereo& b, const char* name) {
    expect(a.L.size() == b.L.size(), name);
    bool ok = a.L.size() == b.L.size();
    for (size_t i = 0; ok && i < a.L.size(); i++) {
        if (a.L[i] != b.L[i] || a.R[i] != b.R[i]) {
            ok = false;
            std::fprintf(stderr, "  first mismatch at %zu (%g vs %g)\n", i, a.L[i], b.L[i]);
        }
    }
    expect(ok, name);
}

static void testOddBlocks() {
    const int N = 512;
    std::vector<float> inL, inR;
    makeInput(inL, inR, N);
    ReverbDSPKernel reference;
    setup(reference);
    Stereo one = renderBlocks(inL, inR, std::vector<int>(N, 1), reference);

    const int ones[1] = {1};
    const int sizes[4] = {1, 37, 100, 511};
    const int mix[8] = {37, 1, 100, 13, 511, 64, 7, 96};
    const int tail[2] = {511, 1};
    const int hundred[1] = {100};
    const int* patterns[] = {ones, sizes, mix, tail, hundred};
    const int counts[] = {1, 4, 8, 2, 1};
    const char* names[] = {
        "1-sample blocks match 1-sample reference",
        "1, 37, 100, 511 match 1-sample reference",
        "mixed odd blocks match 1-sample reference",
        "511 then 1 matches 1-sample reference",
        "100-sample blocks match 1-sample reference",
    };
    for (int p = 0; p < 5; p++) {
        ReverbDSPKernel k;
        setup(k);
        Stereo host = renderBlocks(inL, inR, patternBlocks(N, patterns[p], counts[p]), k);
        expect(finiteStereo(host), names[p]);
        checkIdentical(one, host, names[p]);
    }

    ReverbDSPKernel aligned;
    setup(aligned);
    Stereo blocks64 = renderBlocks(inL, inR, std::vector<int>(N / 64, 64), aligned);
    checkIdentical(one, blocks64, "64-sample blocks match 1-sample reference");
}

struct Ev {
    int sample;
    AUParameterAddress address;
    float value;
    AUAudioFrameCount ramp;
};

static Stereo renderEvents(const std::vector<float>& inL, const std::vector<float>& inR,
                           const std::vector<int>& blocks, const std::vector<Ev>& events,
                           ReverbDSPKernel& k) {
    Stereo out;
    out.L.assign(inL.size(), -999.f);
    out.R.assign(inR.size(), -999.f);
    int pos = 0;
    for (int n : blocks) {
        AURenderEvent storage[8];
        std::memset(storage, 0, sizeof(storage));
        int ne = 0;
        for (const Ev& e : events) {
            // A stamp before this block is included on the first block so a
            // host event from the previous render is still applied, not read as
            // a huge unsigned frame count.
            bool inBlock = e.sample >= pos && e.sample < pos + n;
            bool beforeFirst = pos == 0 && e.sample < 0;
            if (inBlock || beforeFirst) {
                storage[ne].parameter.head.eventType = AURenderEventParameterRamp;
                storage[ne].parameter.head.eventSampleTime = e.sample;
                storage[ne].parameter.parameterAddress = e.address;
                storage[ne].parameter.value = e.value;
                storage[ne].parameter.rampDurationSampleFrames = e.ramp;
                ne++;
            }
        }
        for (int i = 0; i < ne; i++) {
            storage[i].parameter.head.next = (i + 1 < ne) ? &storage[i + 1] : nullptr;
        }
        AudioBufferList inSlice, outSlice;
        std::memset(&inSlice, 0, sizeof(inSlice));
        std::memset(&outSlice, 0, sizeof(outSlice));
        inSlice.mNumberBuffers = 2;
        inSlice.mBuffers[0].mNumberChannels = 1;
        inSlice.mBuffers[0].mData = const_cast<float*>(inL.data() + pos);
        inSlice.mBuffers[0].mDataByteSize = (UInt32)(n * sizeof(float));
        inSlice.mBuffers[1] = inSlice.mBuffers[0];
        inSlice.mBuffers[1].mData = const_cast<float*>(inR.data() + pos);
        outSlice.mNumberBuffers = 2;
        outSlice.mBuffers[0].mNumberChannels = 1;
        outSlice.mBuffers[0].mData = out.L.data() + pos;
        outSlice.mBuffers[0].mDataByteSize = (UInt32)(n * sizeof(float));
        outSlice.mBuffers[1] = outSlice.mBuffers[0];
        outSlice.mBuffers[1].mData = out.R.data() + pos;
        k.setBuffers(&inSlice, &outSlice);
        AudioTimeStamp ts;
        std::memset(&ts, 0, sizeof(ts));
        ts.mSampleTime = pos;
        k.processWithEvents(&ts, (AUAudioFrameCount)n, ne ? &storage[0] : nullptr);
        pos += n;
    }
    return out;
}

static void testEvents() {
    const int N = 512;
    std::vector<float> inL, inR;
    makeInput(inL, inR, N);
    std::vector<Ev> events = {
        {10, ReverbParamMix, 0.f, 0},
        {37, ReverbParamDelay, 5.f, 0},
        {100, ReverbParamTimeMid, 12.f, 128},
        {511, ReverbParamMix, 80.f, 0},
    };
    ReverbDSPKernel whole;
    setup(whole);
    Stereo one = renderEvents(inL, inR, {N}, events, whole);

    const int mixPat[8] = {1, 37, 100, 511, 7, 13, 64, 9};
    ReverbDSPKernel split;
    setup(split);
    Stereo host = renderEvents(inL, inR, patternBlocks(N, mixPat, 8), events, split);
    checkIdentical(one, host, "odd blocks with sample-accurate events match one render");

    // The event has to change the audio. A dry mix is not the untouched wet tail.
    ReverbDSPKernel untouched;
    setup(untouched);
    Stereo wet = renderBlocks(inL, inR, {N}, untouched);
    bool differed = false;
    for (int i = 0; i < N; i++) {
        if (one.L[i] != wet.L[i] || one.R[i] != wet.R[i]) {
            differed = true;
            break;
        }
    }
    expect(differed, "parameter automation changes the render");
    expect(whole.getParameter(ReverbParamMix) == 80.f, "last automation value is the parameter goal");
}

static void testPastEventDoesNotReadPastBlock() {
    const int N = 37;
    std::vector<float> inL, inR;
    makeInput(inL, inR, N);
    ReverbDSPKernel k;
    setup(k);
    std::vector<Ev> events = {
        {-5, ReverbParamMix, 100.f, 0},
    };
    Stereo host = renderEvents(inL, inR, {N}, events, k);
    expect(finiteStereo(host), "event stamped before the buffer stays inside the block");
    expect(k.getParameter(ReverbParamMix) == 100.f, "past event is still applied");
}

static void testRejectsTooManyFrames() {
    ReverbDSPKernel k;
    setup(k);
    k.maximumFramesToRender = 512;
    std::vector<float> inL(513), inR(513), outL(513, 42.f), outR(513, 42.f);
    for (int i = 0; i < 513; i++) {
        inL[i] = 0.2f;
        inR[i] = -0.2f;
    }
    AudioBufferList inBl, outBl;
    std::memset(&inBl, 0, sizeof(inBl));
    std::memset(&outBl, 0, sizeof(outBl));
    inBl.mNumberBuffers = 2;
    inBl.mBuffers[0].mNumberChannels = 1;
    inBl.mBuffers[0].mData = inL.data();
    inBl.mBuffers[0].mDataByteSize = 512 * sizeof(float);
    inBl.mBuffers[1] = inBl.mBuffers[0];
    inBl.mBuffers[1].mData = inR.data();
    outBl.mNumberBuffers = 2;
    outBl.mBuffers[0].mNumberChannels = 1;
    outBl.mBuffers[0].mData = outL.data();
    outBl.mBuffers[0].mDataByteSize = 512 * sizeof(float);
    outBl.mBuffers[1] = outBl.mBuffers[0];
    outBl.mBuffers[1].mData = outR.data();
    k.setBuffers(&inBl, &outBl);
    k.process(513, 0);
    expect(k.testExceeded(), "frameCount above maximumFramesToRender is rejected");
    expect(outL[0] == 42.f && outR[0] == 42.f, "rejected render does not write output");
}

static void testMonoBuffer() {
    ReverbDSPKernel k;
    setup(k);
    const int N = 32;
    std::vector<float> inL(N), outL(N, -1.f);
    for (int i = 0; i < N; i++) {
        inL[i] = 0.25f;
    }
    AudioBufferList inBl, outBl;
    std::memset(&inBl, 0, sizeof(inBl));
    std::memset(&outBl, 0, sizeof(outBl));
    inBl.mNumberBuffers = 1;
    inBl.mBuffers[0].mNumberChannels = 1;
    inBl.mBuffers[0].mData = inL.data();
    inBl.mBuffers[0].mDataByteSize = (UInt32)(N * sizeof(float));
    inBl.mBuffers[1].mData = nullptr;
    outBl.mNumberBuffers = 1;
    outBl.mBuffers[0].mNumberChannels = 1;
    outBl.mBuffers[0].mData = outL.data();
    outBl.mBuffers[0].mDataByteSize = (UInt32)(N * sizeof(float));
    outBl.mBuffers[1].mData = nullptr;
    k.setBuffers(&inBl, &outBl);
    k.process(N, 0);
    bool finite = true;
    for (int i = 0; i < N; i++) {
        if (!std::isfinite(outL[i])) {
            finite = false;
        }
    }
    expect(finite, "a single buffer does not read a missing right channel");
}

static bool sameState(const ReverbDSPKernel::ParameterState& a, const ReverbDSPKernel::ParameterState& b) {
    return a.timeMid == b.timeMid && a.timeLow == b.timeLow && a.crossover == b.crossover
        && a.damping == b.damping && a.delay == b.delay && a.mix == b.mix
        && a.presetNumber == b.presetNumber;
}

static void testStateRoundTrip() {
    ReverbDSPKernel k;
    setup(k);
    expect(k.applyFactoryPreset(2), "Hall preset applies");
    ReverbDSPKernel::ParameterState saved = k.captureParameterState();
    expect(saved.presetNumber == 2, "preset number is stored in the snapshot");
    expect(saved.timeMid == 18.f && saved.mix == 40.f, "Hall preset values are the snapshot");
    k.setParameter(ReverbParamMix, 5.f);
    k.setParameter(ReverbParamTimeMid, 4.f);
    k.restoreParameterState(saved);
    expect(sameState(saved, k.captureParameterState()), "state save/restore round-trips parameters");

    k.init(2, 96000.0);
    k.reset();
    expect(k.getParameter(ReverbParamTimeMid) == 18.f, "sample-rate change does not reset time");
    expect(k.getParameter(ReverbParamMix) == 40.f, "sample-rate change does not reset mix");
    expect(k.getParameter(ReverbParamDelay) == 28.f, "sample-rate change does not reset delay");
    expect(k.testSamplingFrequency() == 96000, "reset keeps the host sample rate");
}

static void testResetClearsState() {
    ReverbDSPKernel fresh;
    setup(fresh);
    expect(fresh.testCoefficientsFinite(), "a new reverb has finite coefficients");
    expect(fresh.testSmootherCoeff() == 0.01f, "smoother coefficient is initialized");
    expect(fresh.testSilenceCounter() == 44100, "a new reverb starts idle");

    ReverbDSPKernel a, b;
    setup(a);
    setup(b);
    const int N = 64;
    std::vector<float> inL, inR;
    makeInput(inL, inR, N);
    Stereo ha = renderBlocks(inL, inR, {N}, a);
    Stereo hb = renderBlocks(inL, inR, {N}, b);
    checkIdentical(ha, hb, "two fresh kernels match on the first block");
    expect(a.testStateEnergy() > 0.f, "rendering an impulse fills delay state");
    expect(a.testSilenceCounter() < 44100, "audio leaves the idle bypass");

    float timeMid = a.getParameter(ReverbParamTimeMid);
    float mix = a.getParameter(ReverbParamMix);
    a.init(2, 48000.0);
    // Establish the running rate, then reset the way a transport stop does.
    Stereo afterRate = renderBlocks(inL, inR, {N}, a);
    expect(finiteStereo(afterRate), "48 kHz render is finite");
    expect(a.testSamplingFrequency() == 48000, "render follows the host sample rate");
    a.reset();
    expect(a.testSamplingFrequency() == 48000, "reset does not retune delays back to 44100");
    expect(a.testStateEnergy() == 0.f, "reset clears every delay buffer");
    expect(a.testSilenceCounter() == 44100, "reset returns the silence bypass to idle");
    expect(a.testUpdateCounter() == 0, "reset clears the coefficient update counter");
    expect(a.getParameter(ReverbParamTimeMid) == timeMid, "reset keeps the time parameter");
    expect(a.getParameter(ReverbParamMix) == mix, "reset keeps the mix parameter");
    float expected = 0.01f * 44100.0f / 48000.0f;
    expect(a.testSmootherCoeff() == expected, "reset retunes the mix smoother to the host rate");
    expect(a.testDryWet() == mix / 100.0f, "reset snaps the wet/dry mix to the parameter");
    expect(a.testCoefficientsFinite(), "reset leaves finite coefficients");
}

static void testPresetEnumeration() {
    int firstCount = 0;
    int secondCount = 0;
    const ReverbFactoryPreset* first = reverbFactoryPresets(&firstCount);
    const ReverbFactoryPreset* second = reverbFactoryPresets(&secondCount);
    expect(first == second, "factory preset enumeration returns the cached table");
    expect(firstCount == secondCount && firstCount == 4, "factory preset count is stable");
    bool numbers[4] = {};
    for (int i = 0; i < firstCount; i++) {
        expect(first[i].name != nullptr && first[i].name[0] != '\0', "preset has a name");
        expect(first[i].number >= 0 && first[i].number < 4, "preset number is in range");
        numbers[first[i].number] = true;
        const ReverbFactoryPreset* found = reverbFactoryPresetWithNumber(first[i].number);
        expect(found == &first[i], "preset lookup returns the cached entry");
    }
    expect(numbers[0] && numbers[1] && numbers[2] && numbers[3], "preset numbers 0 through 3 are present");
    expect(reverbFactoryPresetWithNumber(99) == nullptr, "an unknown preset number is absent");

    ReverbDSPKernel k;
    setup(k);
    expect(k.applyFactoryPreset(0), "default preset applies");
    expect(k.getParameter(ReverbParamTimeMid) == 6.5f, "default preset time");
    expect(k.getParameter(ReverbParamMix) == 20.f, "default preset mix");
    expect(!k.applyFactoryPreset(99), "unknown preset does not apply");
    expect(k.getParameter(ReverbParamMix) == 20.f, "rejected preset leaves parameters alone");
}

int main() {
    testPresetEnumeration();
    testOddBlocks();
    testEvents();
    testPastEventDoesNotReadPastBlock();
    testRejectsTooManyFrames();
    testMonoBuffer();
    testStateRoundTrip();
    testResetClearsState();
    if (g_fails) {
        std::fprintf(stderr, "%d checks failed\n", g_fails);
        return 1;
    }
    std::printf("all kernel block checks passed\n");
    return 0;
}
