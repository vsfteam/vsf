/*****************************************************************************
 *   Copyright(C)2009-2026 by VSF Team                                       *
 *                                                                           *
 *  Licensed under the Apache License, Version 2.0 (the "License");          *
 *  you may not use this file except in compliance with the License.         *
 *  You may obtain a copy of the License at                                  *
 *                                                                           *
 *     http://www.apache.org/licenses/LICENSE-2.0                            *
 *                                                                           *
 *  Unless required by applicable law or agreed to in writing, software      *
 *  distributed under the License is distributed on an "AS IS" BASIS,        *
 *  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied. *
 *  See the License for the specific language governing permissions and      *
 *  limitations under the License.                                           *
 *                                                                           *
 ****************************************************************************/

#ifndef __TEST_SIM_CLOCK_INTERNAL_H__
#define __TEST_SIM_CLOCK_INTERNAL_H__

#include "sim_clock.h"
#include "sim_clock_kernel_stub.h"
#include "component/test/vsf_test/vsf_test.h"

#define SIM_PWM_SIG_ID              0u

typedef struct sim_pwm_drv_t {
    sim_clock_t   *clk;
    sim_wave_t    *wave;
    sim_event_id_t timer_ev;
    uint32_t       period;
    uint32_t       pulse;
    uint32_t       period_shadow;
    uint32_t       pulse_shadow;
    uint8_t        signal_id;
    uint8_t        gpio_level;
    bool           enabled;
    bool           timer_started;
    bool           update_edge;
    bool           reverse;
} sim_pwm_drv_t;

uint32_t sim_clock_test_seed(void);
double sim_clock_wall_ms(void);

void sim_pwm_drv_init(sim_pwm_drv_t *pwm, sim_clock_t *clk, sim_wave_t *wave, uint8_t signal_id);
void sim_pwm_drv_enable(sim_pwm_drv_t *pwm);
void sim_pwm_drv_disable(sim_pwm_drv_t *pwm);
void sim_pwm_drv_set(sim_pwm_drv_t *pwm, uint32_t period, uint32_t pulse);

void sim_clock_run_case_dual_drift(vsf_test_ctx_t *ctx, uint32_t seed);
void sim_clock_run_case_soak_24h(vsf_test_ctx_t *ctx, uint32_t seed);

#endif /* __TEST_SIM_CLOCK_INTERNAL_H__ */
