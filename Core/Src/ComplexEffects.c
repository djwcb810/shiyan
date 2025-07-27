#include "ComplexEffects.h"

// ================== 复合灯效函数实现 ==================

void ComplexEffect_GlobalFade_Cycle(WS2812B_Strip_t* strip_hw, App_Strip_Logic_t* strip_logic)
{
    switch(strip_logic->effect_stage) {
        case EFFECT_STAGE_FADE_IN:
            if (LightEffect_GlobalFadeIn_Strip(strip_hw, &strip_logic->global_fade_param) == EFFECT_COMPLETE) {
                strip_logic->effect_stage = EFFECT_STAGE_HOLD;
                strip_logic->effect_timer = 0;
            }
            break;
        case EFFECT_STAGE_HOLD:
            strip_logic->effect_timer += SYSTEM_TICK_MS;
            if(strip_logic->effect_timer >= 2000) {
                strip_logic->effect_stage = EFFECT_STAGE_FADE_OUT;
            }
            break;
        case EFFECT_STAGE_FADE_OUT:
            if (LightEffect_GlobalFadeOut_Strip(strip_hw, &strip_logic->global_fade_param) == EFFECT_COMPLETE) {
                strip_logic->effect_stage = EFFECT_STAGE_WAIT;
                strip_logic->effect_timer = 0;
            }
            break;
        case EFFECT_STAGE_WAIT:
            strip_logic->effect_timer += SYSTEM_TICK_MS;
            if(strip_logic->effect_timer >= 1000) {
                strip_logic->effect_stage = EFFECT_STAGE_FADE_IN;
            }
            break;
        default:
            strip_logic->effect_stage = EFFECT_STAGE_FADE_IN;
            break;
    }
}

void ComplexEffect_SequentialFade_Cycle(WS2812B_Strip_t* strip_hw, App_Strip_Logic_t* strip_logic)
{
    switch(strip_logic->effect_stage) {
        case EFFECT_STAGE_FADE_IN:
            if (LightEffect_SequentialFadeIn_Strip(strip_hw, &strip_logic->seq_fade_param) == EFFECT_COMPLETE) {
                strip_logic->effect_stage = EFFECT_STAGE_HOLD;
                strip_logic->effect_timer = 0;
            }
            break;
        case EFFECT_STAGE_HOLD:
            strip_logic->effect_timer += SYSTEM_TICK_MS;
            if(strip_logic->effect_timer >= 2000) {
                strip_logic->effect_stage = EFFECT_STAGE_FADE_OUT;
            }
            break;
        case EFFECT_STAGE_FADE_OUT:
            if (LightEffect_SequentialFadeOut_Strip(strip_hw, &strip_logic->seq_fade_param) == EFFECT_COMPLETE) {
                strip_logic->effect_stage = EFFECT_STAGE_WAIT;
                strip_logic->effect_timer = 0;
            }
            break;
        case EFFECT_STAGE_WAIT:
            strip_logic->effect_timer += SYSTEM_TICK_MS;
            if(strip_logic->effect_timer >= 1000) {
                strip_logic->effect_stage = EFFECT_STAGE_FADE_IN;
            }
            break;
        default:
            strip_logic->effect_stage = EFFECT_STAGE_FADE_IN;
            break;
    }
} 