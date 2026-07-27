#ifndef ION_TIMER_H
#define ION_TIMER_H

/* Opaque ION timer handle */
typedef void* ion_timer_handle;

ion_err_t ion_timer_init(ion_timer_handle *timer);
ion_err_t ion_timer_deinit(ion_timer_handle *timer);

ion_err_t ion_timer_sleep(ion_timer_handle timer, long ms);
ion_err_t ion_timer_set_timeout(ion_timer_handle timer, long ms);

ion_err_t ion_timer_is_expired(ion_timer_handle timer);
ion_err_t ion_timer_get_timeleft(ion_timer_handle timer, long *timeleft_ms);

#endif /* ION_TIMER_H */