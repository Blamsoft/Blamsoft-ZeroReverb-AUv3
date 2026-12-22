#ifndef ReverbPresets_hpp
#define ReverbPresets_hpp

// Factory presets for Zero Reverb. The table is a function-local static so
// every caller, including the audio unit's cached AUAudioUnitPreset list,
// sees the same addresses and the same numbers for the life of the process.
// GarageBand matches a saved preset by number; those numbers must not change.

struct ReverbFactoryPreset {
    const char *name;
    int number;
    float timeMid;
    float timeLow;
    float crossover;
    float damping;
    float delay;
    float mix;
};

inline const ReverbFactoryPreset *reverbFactoryPresets(int *count) {
    static const ReverbFactoryPreset table[] = {
        { "Default", 0, 6.5f, 6.5f, 250.0f, 5700.0f, 50.0f, 20.0f },
        { "Room", 1, 1.4f, 1.6f, 220.0f, 8000.0f, 12.0f, 28.0f },
        { "Hall", 2, 18.0f, 22.0f, 160.0f, 4200.0f, 28.0f, 40.0f },
        { "Plate", 3, 3.5f, 2.8f, 500.0f, 10000.0f, 8.0f, 32.0f },
    };
    static const ReverbFactoryPreset *cached = table;
    if (count) {
        *count = (int)(sizeof(table) / sizeof(table[0]));
    }
    return cached;
}

inline const ReverbFactoryPreset *reverbFactoryPresetWithNumber(int number) {
    int count = 0;
    const ReverbFactoryPreset *presets = reverbFactoryPresets(&count);
    for (int i = 0; i < count; ++i) {
        if (presets[i].number == number) {
            return &presets[i];
        }
    }
    return 0;
}

#endif
