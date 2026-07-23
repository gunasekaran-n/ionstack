/*
Note: 

- No object lifetime management. So User have to control 
  when to deinit handle safely. 
  ie No thread may be blocked inside ion_event_wait() when ion_event_deinit() is called.

- Designed as event state handler, it used to thread synchronisation 
  by using pthread condition variable.

- Main purpose is to put one thread for sleep until some condition is achived.
  once conditioned achived and notified, this system automatically clear the event.

- Event-state as a notification (clear event after wait) -> implemented
- Event-state as a persistent condition 
  (do not clear evnent, user take care of clearing event)
  Not implemented yet.

TODO:

- Currently, the event state handler is sufficient to 
  support thread synchronization operations in the IoT network stack library. 
  In the future, if support for managing multiple simultaneous events is required, 
  a separate event group handler module will be designed and implemented.

- The event group handler extends the functionality of the event state handler 
  by supporting multiple events using bit-level mapping[bitmask in event value].

- Unlike the event state handler, 
  which maintains a single event value at a time, 
  the event group handler maintains multiple event flags within a single bitmask. 
  This allows multiple events to be set simultaneously, and 
  threads can wait for specific event conditions based on the required event bits.

- The event group handler will support features such as:
  1. [WAIT_FOR_ALL] Waiting for all specified events to occur.
  2. [WAIT_FOR_ANY] Waiting for any one of the specified events to occur.
  3. [NO_CLEARING_AFTER_WAIT] Persistent events, where event bits remain set until explicitly cleared.
  4. [CLEAR_AFTER_WAIT] Event notifications, where events are consumed or cleared after being handled.

*/

#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <pthread.h>
#include <time.h>
#include <errno.h>

#include "ion_types.h"
#include "ion_os_event.h"


#define _ION_EVT_MAGIC_KEY    0X455654 /*EVT*/
#define _ION_EVT_CLEAR_VAL    0X00


/* Linux Event Context */
typedef struct
{
  unsigned int magic;
  pthread_condattr_t cond_attr;
  pthread_cond_t cond;
  pthread_mutex_t mtx;
  int evt_value;
}ion_evt_ctx;


static void _ion_event_conv_timepsec(uint32_t milli_secs,
                              struct timespec *ts)
{
  clock_gettime(CLOCK_MONOTONIC, ts);
  ts->tv_sec += milli_secs / 1000;
  ts->tv_nsec += (milli_secs % 1000) * 1000000;
  if(ts->tv_nsec >= 1000000000)
  {
      ts->tv_sec++;
      ts->tv_nsec -= 1000000000;
  }
}

ion_err_t ion_event_init(ion_event_handle *event)
{

  ion_err_t ret = ion_err_unspecified;
  ion_evt_ctx *handle = NULL;
  int platform_err;
  ion_boolean cond_attr_initialised =0;
  ion_boolean cond_initialised =0;
  ion_boolean mtx_initialised =0;
  
  do
  {
    if(event == NULL)
    {
      ret = ion_err_invalid_arg;
      break;
    }
    *event = NULL;
    handle = (ion_evt_ctx *)calloc(1, sizeof(ion_evt_ctx));
    if(handle == NULL)
    {
      ret = ion_err_mem_error;
      break;
    }

    platform_err = pthread_mutex_init(&handle->mtx, NULL);
    if( platform_err != 0 )
    {
      ret = ion_event_err_operation;
      break;
    }
    mtx_initialised =1;

    /* always  returns zero as per linux man page */
    pthread_condattr_init(&handle->cond_attr);
    cond_attr_initialised =1;

    /* For timed condition variable wait, this clock type set is mandatory */
    platform_err = pthread_condattr_setclock( &handle->cond_attr, CLOCK_MONOTONIC);
    if( platform_err != 0 )
    {
      ret = ion_event_err_operation;
      break;
    }
    
    platform_err =pthread_condattr_setpshared(&handle->cond_attr, PTHREAD_PROCESS_PRIVATE);
    if( platform_err != 0 )
    {
      ret = ion_event_err_operation;
      break;
    }

    /* Initialising pthread conditional variable, No return err code */
    pthread_cond_init(&handle->cond, &handle->cond_attr);
    cond_initialised =1;

    handle->magic = _ION_EVT_MAGIC_KEY;
    handle->evt_value  = _ION_EVT_CLEAR_VAL; 
    *event = handle;
    ret = ion_err_none;
  }
  while(0);

  if(ret != ion_err_none)
  {
    if(handle)
    {
      if(mtx_initialised)
      {
        pthread_mutex_destroy(&handle->mtx);
      }

      if(cond_initialised)
      {
        pthread_cond_destroy(&handle->cond);
      }

      if(cond_attr_initialised)
      {
        pthread_condattr_destroy(&handle->cond_attr);
      }
      free(handle);
    }
  }
  return ret;
}

ion_err_t ion_event_set(ion_event_handle event, int value)
{

  ion_err_t ret = ion_err_unspecified;
  ion_evt_ctx *handle = NULL;
  int plat_err = -1;
  ion_boolean mutexlocked = 0;

  do
  {
    if(event == NULL)
    {
      ret = ion_err_invalid_arg;
      break;
    }

    handle = (ion_evt_ctx *)event;
    if(handle->magic != _ION_EVT_MAGIC_KEY)
    {
      ret = ion_err_invalid_hnd;
      break;
    }

    plat_err = pthread_mutex_lock(&handle->mtx);
    if(plat_err != 0)
    {
      ret = ion_event_err_operation;
      break;
    }
    mutexlocked =1;

    handle->evt_value = value;
    plat_err = pthread_cond_signal( &handle->cond);
    if(plat_err != 0)
    {
      ret = ion_event_err_operation;
      break;
    }

    plat_err = pthread_mutex_unlock(&handle->mtx);
    if(plat_err != 0)
    {
      ret = ion_event_err_operation;
      break;
    }
    mutexlocked =0;
    ret = ion_err_none;
  }
  while(0);
  if(mutexlocked)
  {
    pthread_mutex_unlock(&handle->mtx);
  }
  return ret;
}

ion_err_t ion_event_wait(ion_event_handle event, int value)
{
  ion_err_t ret = ion_err_unspecified;
  ion_evt_ctx *handle = NULL;
  int plat_err = -1;
  ion_boolean mutexlocked = 0;
  do
  {
    if(event == NULL)
    {
      ret = ion_err_invalid_arg;
      break;
    }

    handle = (ion_evt_ctx *)event;
    if(handle->magic != _ION_EVT_MAGIC_KEY)
    {
      ret = ion_err_invalid_hnd;
      break;
    }

    plat_err = pthread_mutex_lock(&handle->mtx);
    if(plat_err != 0)
    {
      ret = ion_event_err_operation;
      break;
    }
    mutexlocked = 1;

    while(handle->evt_value != value)
    {
      pthread_cond_wait(&handle->cond, &handle->mtx);
    }

    handle->evt_value = _ION_EVT_CLEAR_VAL;
    plat_err = pthread_mutex_unlock(&handle->mtx);
    if(plat_err != 0)
    {
      ret = ion_event_err_operation;
      break;
    }
    mutexlocked = 0;

    ret = ion_err_none;
  }
  while(0);
  if(mutexlocked)
  {
    pthread_mutex_unlock(&handle->mtx);
  }
  return ret;
}

ion_err_t ion_event_timedwait(ion_event_handle event, int value, long timeout_ms)
{

  ion_err_t ret = ion_err_unspecified;
  ion_evt_ctx *handle = NULL;
  struct timespec ts;
  int plat_err = -1;
  ion_boolean mutexlocked = 0;
  do
  {
    if(event == NULL)
    {
      ret = ion_err_invalid_arg;
      break;
    }

    handle = (ion_evt_ctx *)event;
    if(handle->magic != _ION_EVT_MAGIC_KEY)
    {
      ret = ion_err_invalid_hnd;
      break;
    }

    _ion_event_conv_timepsec( timeout_ms, &ts);

    plat_err = pthread_mutex_lock(&handle->mtx);
    if(plat_err != 0)
    {
      ret = ion_event_err_operation;
      break;
    }
    mutexlocked = 1;

    while(handle->evt_value != value)
    {
      plat_err = pthread_cond_timedwait(&handle->cond, &handle->mtx, &ts);
      if(plat_err != 0)
      {
        if(plat_err == ETIMEDOUT)
        {
          ret = ion_event_err_timeout;
          break;
        }
        ret = ion_event_err_operation;
        break;
      }
    }

    handle->evt_value = _ION_EVT_CLEAR_VAL;

    plat_err = pthread_mutex_unlock(&handle->mtx);
    if(plat_err != 0)
    {
      ret = ion_event_err_operation;
      break;
    }
    mutexlocked = 0;
    ret = ion_err_none;
  }
  while(0);
  if(mutexlocked)
  {
    pthread_mutex_unlock(&handle->mtx);
  }
  return ret;
}

ion_err_t ion_event_clear(ion_event_handle event)
{
  ion_err_t ret = ion_err_unspecified;
  ion_evt_ctx *handle = NULL;
  ion_boolean mutexlocked = 0;
  int plat_err = -1;  
  do
  {
    if(event == NULL)
    {
      ret = ion_err_invalid_arg;
      break;
    }

    handle = (ion_evt_ctx *)event;
    if(handle->magic != _ION_EVT_MAGIC_KEY)
    {
      ret = ion_err_invalid_hnd;
      break;
    }

    plat_err = pthread_mutex_lock(&handle->mtx);
    if(plat_err != 0)
    {
      ret = ion_event_err_operation;
      break;
    }
    mutexlocked = 1;

    handle->evt_value = _ION_EVT_CLEAR_VAL;

    plat_err = pthread_mutex_unlock(&handle->mtx);
    if(plat_err != 0)
    {
      ret = ion_event_err_operation;
      break;
    }
    mutexlocked = 0;

    ret = ion_err_none;

  }
  while(0);
  if(mutexlocked)
  {
    pthread_mutex_unlock(&handle->mtx);
  }
  return ret;
}

ion_err_t ion_event_deinit(ion_event_handle *event)
{
  ion_err_t ret = ion_err_unspecified;
  ion_evt_ctx *handle = NULL;
  ion_boolean mutexlocked = 0;
  int plat_err = -1;  
  do
  {
    if(event == NULL)
    {
      ret = ion_err_invalid_arg;
      break;
    }

    handle = (ion_evt_ctx *)(*event);
    if(handle->magic != _ION_EVT_MAGIC_KEY)
    {
      ret = ion_err_invalid_hnd;
      break;
    }

    plat_err = pthread_mutex_lock(&handle->mtx);
    if(plat_err != 0)
    {
      ret = ion_event_err_operation;
      break;
    }
    mutexlocked = 1;

    handle->evt_value = _ION_EVT_CLEAR_VAL;
    pthread_condattr_destroy(&handle->cond_attr);
    pthread_cond_destroy(&handle->cond);
    pthread_mutex_unlock(&handle->mtx);

    mutexlocked = 0;

    handle->magic =0;
    free(handle);
    *event = NULL;

    ret = ion_err_none;
  }
  while(0);
  return ret;
}


