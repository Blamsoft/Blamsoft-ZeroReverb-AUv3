#include <math.h>
#include <stdio.h>
#include "Reverb.h"

reverb_t::reverb_t(data_t const *const properties_init) :
	properties(properties_init), reverb_enable_prev(false), silence_counter(44100) {
	zita_rev1_stereo = new mydsp();
	zita_rev1_stereo->init(INTERNAL_SAMPLE_RATE);
	reverb_mix_value_filtered = 0.0;
	reverb_mix_value_filtered_prev = 0.0;
	dry_wet = 0.0;
	velocity = 0;
	random = 0.0;
	note_number = 0;
	voice = 0;
	update_counter = 0;
	system_sample_rate_prev = 0;
}

reverb_t::~reverb_t() {
	delete zita_rev1_stereo;
}

void reverb_t::reset(void) {
	zita_rev1_stereo->init(INTERNAL_SAMPLE_RATE);
}

void reverb_t::tick(int system_sample_rate, TJBox_Float32 *samples) {
	if ((properties->reverb_enable && !reverb_enable_prev) || (system_sample_rate != system_sample_rate_prev)) {
		zita_rev1_stereo->init(system_sample_rate);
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
			zita_rev1_stereo->set_del(properties->reverb_delay_value);
			zita_rev1_stereo->set_t60m(reverb_time_mid_value);
			zita_rev1_stereo->set_t60l(reverb_time_low_value);
			zita_rev1_stereo->set_xover(properties->reverb_crossover_value);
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
