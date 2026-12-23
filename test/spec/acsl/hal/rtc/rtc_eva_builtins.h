#ifndef VSF_TEST_RTC_EVA_BUILTINS_H
#define VSF_TEST_RTC_EVA_BUILTINS_H

/*@ requires minimum <= maximum;
    assigns \result \from minimum, maximum;
    ensures minimum <= \result <= maximum;
*/
extern int Frama_C_interval(int minimum, int maximum);
extern void Frama_C_show_each_rtc_return(int weekday, int valid, int epoch_time);
extern void Frama_C_show_each_rtc_valid_accept(int weekday);
extern void Frama_C_show_each_rtc_valid_reject(int weekday);
extern void Frama_C_show_each_rtc_epoch_accept(int weekday);
extern void Frama_C_show_each_rtc_epoch_reject(int weekday);

#endif
