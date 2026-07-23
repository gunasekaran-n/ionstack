#ifndef ION_MUTEX_H
#define ION_MUTEX_H

/* Opaque ION mutex handle */
typedef void* ion_mutex_handle;

typedef enum
{
  ion_mutex_type_normal =0,
  ion_mutex_type_recursive =1
}ion_mutex_type_t;

ion_err_t ion_mutex_init(ion_mutex_handle *mutex, ion_mutex_type_t type);

ion_err_t ion_mutex_lock(ion_mutex_handle mutex);
ion_err_t ion_mutex_timedlock(ion_mutex_handle mutex, long milli_secs);
ion_err_t ion_mutex_trylock(ion_mutex_handle mutex);

ion_err_t ion_mutex_unlock(ion_mutex_handle mutex);

ion_err_t ion_mutex_deinit(ion_mutex_handle *mutex);

#endif /* ION_MUTEX_H */