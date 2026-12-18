#include <math.h>
#include <stdio.h>
#include "Reverb.h"

static float clampf(float value, float low, float high) {
	if (!(value >= low)) {
		return low;
	}
	if (value > high) {
		return high;
	}
	return value;
}

static float accumulate(const float *data, int count, float energy) {
	for (int i = 0; i < count; ++i) {
		energy += fabsf(data[i]);
	}
	return energy;
}

float mydsp::stateEnergy() const {
	float energy = 0.0f;
	energy = accumulate(fVec0, 16384, energy);
	energy = accumulate(fVec1, 16384, energy);
	energy = accumulate(fVec2, 4096, energy);
	energy = accumulate(fVec3, 16384, energy);
	energy = accumulate(fVec4, 2048, energy);
	energy = accumulate(fVec5, 16384, energy);
	energy = accumulate(fVec6, 4096, energy);
	energy = accumulate(fVec7, 16384, energy);
	energy = accumulate(fVec8, 2048, energy);
	energy = accumulate(fVec9, 32768, energy);
	energy = accumulate(fVec10, 16384, energy);
	energy = accumulate(fVec11, 4096, energy);
	energy = accumulate(fVec12, 16384, energy);
	energy = accumulate(fVec13, 4096, energy);
	energy = accumulate(fVec14, 32768, energy);
	energy = accumulate(fVec15, 2048, energy);
	energy = accumulate(fVec16, 32768, energy);
	energy = accumulate(fVec17, 4096, energy);
	energy = accumulate(fRec0, 3, energy);
	energy = accumulate(fRec1, 3, energy);
	energy = accumulate(fRec2, 3, energy);
	energy = accumulate(fRec3, 3, energy);
	energy = accumulate(fRec4, 3, energy);
	energy = accumulate(fRec5, 3, energy);
	energy = accumulate(fRec6, 3, energy);
	energy = accumulate(fRec7, 3, energy);
	energy = accumulate(fRec8, 2, energy);
	energy = accumulate(fRec10, 2, energy);
	energy = accumulate(fRec11, 2, energy);
	energy = accumulate(fRec12, 2, energy);
	energy = accumulate(fRec14, 2, energy);
	energy = accumulate(fRec15, 2, energy);
	energy = accumulate(fRec16, 2, energy);
	energy = accumulate(fRec18, 2, energy);
	energy = accumulate(fRec19, 2, energy);
	energy = accumulate(fRec20, 2, energy);
	energy = accumulate(fRec22, 2, energy);
	energy = accumulate(fRec23, 2, energy);
	energy = accumulate(fRec24, 2, energy);
	energy = accumulate(fRec26, 2, energy);
	energy = accumulate(fRec27, 2, energy);
	energy = accumulate(fRec28, 2, energy);
	energy = accumulate(fRec30, 2, energy);
	energy = accumulate(fRec31, 2, energy);
	energy = accumulate(fRec32, 2, energy);
	energy = accumulate(fRec34, 2, energy);
	energy = accumulate(fRec35, 2, energy);
	energy = accumulate(fRec36, 2, energy);
	energy = accumulate(fRec38, 2, energy);
	energy = accumulate(fRec39, 2, energy);
	return energy;
}

reverb_t::reverb_t(data_t const *const properties_init) :
	update_counter(0),
	silence_counter(44100),
	zita_rev1_stereo(new mydsp()),
	reverb_enable_prev(false),
	system_sample_rate_prev(0),
	dry_wet(0.2f),
	iir_new(0.01f),
	iir_old(0.99f),
	reverb_time_low_value(6.5f),
	reverb_time_mid_value(6.5f),
	reverb_damping_value(5.7f),
	reverb_mix_value(0.2f),
	reverb_mix_value_filtered(0.2f),
	reverb_mix_value_filtered_prev(0.2f),
	properties(properties_init),
	velocity(0),
	random(0.0f),
	note_number(0),
	voice(0) {
	zita_rev1_stereo->init(INTERNAL_SAMPLE_RATE);
	apply_sliders(reverb_time_mid_value, reverb_time_low_value, 250.0f, reverb_damping_value, 0.05f);
}

reverb_t::~reverb_t() {
	delete zita_rev1_stereo;
}

void reverb_t::apply_sliders(float time_mid, float time_low, float crossover_hz, float damping_khz, float delay_seconds) {
	time_mid = clampf(time_mid, 1.0f, 42.0f);
	time_low = clampf(time_low, 1.0f, 42.0f);
	crossover_hz = clampf(crossover_hz, 50.0f, 1000.0f);
	damping_khz = clampf(damping_khz, 1.5f, 22.0f);
	delay_seconds = clampf(delay_seconds, 0.0f, 0.25f);
	reverb_time_mid_value = time_mid;
	reverb_time_low_value = time_low;
	reverb_damping_value = damping_khz;
	zita_rev1_stereo->set_del(delay_seconds);
	zita_rev1_stereo->set_t60m(time_mid);
	zita_rev1_stereo->set_t60l(time_low);
	zita_rev1_stereo->set_xover(crossover_hz);
	zita_rev1_stereo->set_damp(damping_khz);
}

void reverb_t::capture_properties_and_apply() {
	apply_sliders(properties->reverb_time_mid_value,
		properties->reverb_time_low_value,
		properties->reverb_crossover_value,
		properties->reverb_damping_value,
		properties->reverb_delay_value);
	reverb_mix_value = clampf(properties->reverb_mix_filtered, 0.0f, 1.0f);
}

static bool finiteValue(float value) {
	return value == value && value < 1.0e20f && value > -1.0e20f;
}

bool reverb_t::coefficientsFinite() const {
	return finiteValue(iir_new) && finiteValue(iir_old)
		&& finiteValue(dry_wet)
		&& finiteValue(reverb_time_low_value)
		&& finiteValue(reverb_time_mid_value)
		&& finiteValue(reverb_damping_value)
		&& finiteValue(reverb_mix_value)
		&& finiteValue(reverb_mix_value_filtered)
		&& zita_rev1_stereo != 0;
}

void reverb_t::reset(int system_sample_rate, float time_mid, float time_low, float crossover_hz, float damping_khz, float delay_seconds, float mix) {
	if (system_sample_rate < 1) {
		system_sample_rate = INTERNAL_SAMPLE_RATE;
	}
	mix = clampf(mix, 0.0f, 1.0f);
	// init() retunes every delay length for this rate and zeros every buffer.
	// Doing that at INTERNAL_SAMPLE_RATE left a 48 kHz (and any non-44100)
	// stream on the 44100 network after the host rate was already current,
	// because the next tick then saw no sample-rate change and skipped init.
	zita_rev1_stereo->init(system_sample_rate);
	system_sample_rate_prev = system_sample_rate;
	apply_sliders(time_mid, time_low, crossover_hz, damping_khz, delay_seconds);
	dry_wet = mix;
	reverb_mix_value = mix;
	reverb_mix_value_filtered = mix;
	reverb_mix_value_filtered_prev = mix;
	iir_new = 0.01f * 44100.0f / (float)system_sample_rate;
	iir_old = 1.0f - iir_new;
	silence_counter = 44100;
	update_counter = 0;
	reverb_enable_prev = properties->reverb_enable != 0;
	velocity = 0;
	random = 0.0f;
	note_number = 0;
	voice = 0;
}

void reverb_t::tick(int system_sample_rate, TJBox_Float32 *samples) {
	if (system_sample_rate < 1) {
		system_sample_rate = INTERNAL_SAMPLE_RATE;
	}
	if ((properties->reverb_enable && !reverb_enable_prev) || (system_sample_rate != system_sample_rate_prev)) {
		zita_rev1_stereo->init(system_sample_rate);
		// instanceInit restores the Faust slider defaults (2 s / 60 ms).
		// Put the current parameter goals back before the next sample.
		capture_properties_and_apply();
		iir_new = 0.01f * 44100.0f / (float)system_sample_rate;
		iir_old = 1.0f - iir_new;
	}
	reverb_enable_prev = properties->reverb_enable != 0;
	system_sample_rate_prev = system_sample_rate;
	if (properties->reverb_enable) {
		if (my_fabs(samples[0]) > 2e-8 || my_fabs(samples[1]) > 2e-8) {
			silence_counter = 0;
		}
		if (silence_counter < 44100) {
			if (update_counter == 0) {
				update_counter = REVERB_UPDATE_DIVIDER;
				update_counter--;

				// Time Low
				reverb_time_low_value = properties->reverb_time_low_value;
				if (reverb_time_low_value < 1.0f) {
					reverb_time_low_value = 1.0f;
				}
				else if (reverb_time_low_value > 42.0f) {
					reverb_time_low_value = 42.0f;
				}

				// Time Mid
				reverb_time_mid_value = properties->reverb_time_mid_value;
				if (reverb_time_mid_value < 1.0f) {
					reverb_time_mid_value = 1.0f;
				}
				else if (reverb_time_mid_value > 42.0f) {
					reverb_time_mid_value = 42.0f;
				}

				// Damping
				reverb_damping_value = properties->reverb_damping_value;
				if (reverb_damping_value < 1.5f) {
					reverb_damping_value = 1.5f;
				}
				else if (reverb_damping_value > 22.0f) {
					reverb_damping_value = 22.0f;
				}

				// Mix
				reverb_mix_value = properties->reverb_mix_filtered;
				if (reverb_mix_value < 0.0) {
					reverb_mix_value = 0.0;
				}
				else if (reverb_mix_value > 1.0f) {
					reverb_mix_value = 1.0f;
				}

				iir_new = 0.01f*44100.0f/system_sample_rate;
				iir_old = 1.0f - iir_new;

			}
			else {
				update_counter--;
			}
			// modulation filtering
			reverb_mix_value_filtered = iir_old*reverb_mix_value_filtered + iir_new*reverb_mix_value;
			// effect
			// Crossover is not held by the 64-sample cache. A 0 Hz value
			// makes the Faust low-pass compute 1/tan(0).
			zita_rev1_stereo->set_del(clampf(properties->reverb_delay_value, 0.0f, 0.25f));
			zita_rev1_stereo->set_t60m(reverb_time_mid_value);
			zita_rev1_stereo->set_t60l(reverb_time_low_value);
			zita_rev1_stereo->set_xover(clampf(properties->reverb_crossover_value, 50.0f, 1000.0f));
			zita_rev1_stereo->set_damp(reverb_damping_value);
			TJBox_Float32 l_in_sample = samples[0];
			TJBox_Float32 r_in_sample = samples[1];
			TJBox_Float32 *inputs[2] = {&l_in_sample, &r_in_sample}; 
			TJBox_Float32 l_out_sample;
			TJBox_Float32 r_out_sample;
			TJBox_Float32 *outputs[2] = {&l_out_sample, &r_out_sample}; 
			zita_rev1_stereo->compute(1, inputs, outputs);
			if (reverb_mix_value_filtered != reverb_mix_value_filtered_prev) {
                dry_wet = reverb_mix_value_filtered;
                //dry_wet = logf(1.0f + 1.718281828459046f*reverb_mix_value_filtered);
				//dry_wet = sqrt(properties->reverb_mix_filtered);
				reverb_mix_value_filtered_prev = reverb_mix_value_filtered;
			}
			samples[0] = dry_wet*l_out_sample + (1 - dry_wet)*samples[0];
			samples[1] = dry_wet*r_out_sample + (1 - dry_wet)*samples[1];
			samples[0] *= 1.0f + 0.75f*dry_wet;
			samples[1] *= 1.0f + 0.75f*dry_wet;
			silence_counter++;
		}
		if (my_fabs(samples[0]) > 2e-8 || my_fabs(samples[1]) > 2e-8) {
			silence_counter = 0;
		}
	}
}
