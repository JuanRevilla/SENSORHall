#include <stdio.h>

#include "driver/adc.h"
#include "esp_private/adc_share_hw_ctrl.h"
#include "hal/adc_ll.h"
#include "hal/adc_hal_common.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

// duplicate this because it is static in adc_legacy.h
static esp_err_t adc_hal_convert(adc_unit_t adc_n, int channel, int *out_raw)
{
    uint32_t event = (adc_n == ADC_UNIT_1) ? ADC_LL_EVENT_ADC1_ONESHOT_DONE : ADC_LL_EVENT_ADC2_ONESHOT_DONE;
    adc_oneshot_ll_clear_event(event);
    adc_oneshot_ll_disable_all_unit();
    adc_oneshot_ll_enable(adc_n);
    adc_oneshot_ll_set_channel(adc_n, channel);

    adc_oneshot_ll_start(adc_n); // was adc_hal_onetime_start(adc_n);

    while (adc_oneshot_ll_get_event(event) != true) {
        ;
    }

    *out_raw = adc_oneshot_ll_get_raw_result(adc_n);
    if (adc_oneshot_ll_raw_check_valid(adc_n, *out_raw) == false) {
        return ESP_ERR_INVALID_STATE;
    }

    //HW workaround: when enabling periph clock, this should be false
    adc_oneshot_ll_disable_all_unit();

    return ESP_OK;
}


static int adc_hal_hall_convert(void)
{
    int Sens_Vp0;
    int Sens_Vn0;
    int Sens_Vp1;
    int Sens_Vn1;
    int hall_value;
    // convert for 4 times with different phase and outputs
    adc_ll_hall_phase_disable(); // hall phase
    adc_hal_convert(ADC_UNIT_1, ADC_CHANNEL_0, &Sens_Vp0);
    adc_hal_convert(ADC_UNIT_1, ADC_CHANNEL_3, &Sens_Vn0);
    adc_ll_hall_phase_enable();
    adc_hal_convert(ADC_UNIT_1, ADC_CHANNEL_0, &Sens_Vp1);
    adc_hal_convert(ADC_UNIT_1, ADC_CHANNEL_3, &Sens_Vn1);
    hall_value = (Sens_Vp1 - Sens_Vp0) - (Sens_Vn1 - Sens_Vn0);
    return hall_value;
}


static int hall_sensor_get_value(void)    //hall sensor without LNA
{
    int hall_value;

    adc_lock_acquire(ADC_UNIT_1);
    extern portMUX_TYPE rtc_spinlock;
    
    portENTER_CRITICAL(&rtc_spinlock); // was ADC_ENTER_CRITICAL();
    /* disable other peripherals. */
    adc_ll_amp_disable();
    RTCIO.hall_sens.xpd_hall = 1;  // was adc_hal_hall_enable();
    // set controller
    adc_ll_set_controller(ADC_UNIT_1, ADC_LL_CTRL_RTC);  // was adc_hal_set_controller(ADC_UNIT_1, ADC_CTRL_RTC);
    hall_value = adc_hal_hall_convert();
    RTCIO.hall_sens.xpd_hall = 0;  // was adc_hal_hall_disable();
    portEXIT_CRITICAL(&rtc_spinlock); // was ADC_EXIT_CRITICAL();

    adc_lock_release(ADC_UNIT_1);
    return hall_value;
}


int hall_sensor_read(void)
{
    adc1_config_channel_atten(ADC1_CHANNEL_0, ADC_ATTEN_DB_0);
    adc1_config_channel_atten(ADC1_CHANNEL_3, ADC_ATTEN_DB_0);
    return hall_sensor_get_value();
}
void app_main(void)
{
    int cuentame = 0;
    int valorhallinicial =  hall_sensor_read();
    int valoractual = 0;
    while(1){
        valoractual = hall_sensor_read();
        if(valoractual < valorhallinicial *0.8){
            printf("Iman Detectado\n");
        }
        cuentame++;
        if(cuentame % 100 == 0){
            printf("EL valor actual es %d\n", valoractual);
        }
        vTaskDelay(10/portTICK_PERIOD_MS);
    }
    
}
