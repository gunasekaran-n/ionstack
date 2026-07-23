#ifndef ION_EVENT_H
#define ION_EVENT_H

/* Opaque ION event handle */
typedef void* ion_event_handle;

ion_err_t ion_event_init(ion_event_handle *event);
ion_err_t ion_event_set(ion_event_handle event, int value);
ion_err_t ion_event_clear(ion_event_handle event);
ion_err_t ion_event_wait(ion_event_handle event, int value);
ion_err_t ion_event_timedwait(ion_event_handle event, int value, long timeout_ms);
ion_err_t ion_event_deinit(ion_event_handle *event);

#endif /* ION_EVENT_H */