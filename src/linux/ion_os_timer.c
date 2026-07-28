#include <stdlib.h>
#include <stdint.h>
#include <time.h>

#include "ion_types.h"
#include "ion_os_timer.h"

#define _ION_TMR_MAGIC_KEY 0x544D5273 /* TMRs , Timer sync*/

typedef struct
{
  unsigned int magic;
  long settime_ms;
  long expirytime_ms;
  ion_boolean expired;
}ion_tmr_ctx;


static inline long _ion_timer_timespec_to_ms(struct timespec *ts)
{
  return (long)ts->tv_sec * 1000L + ts->tv_nsec / 1000000L;
}
static inline struct timespec _ion_timer_ms_to_timespec(uint32_t ms)
{
  struct timespec ts;
  ts.tv_sec  = ms / 1000;
  ts.tv_nsec = (ms % 1000) * 1000000L;
  return ts;
}

static inline long now_ms(void)
{
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return (long)ts.tv_sec * 1000L + ts.tv_nsec / 1000000L;
}

static void _ion_timer_deadline_from_ms(uint32_t milli_secs,
                              struct timespec *ts)
{
  clock_gettime(CLOCK_MONOTONIC, ts);
  ts->tv_sec += milli_secs / 1000;
  ts->tv_nsec += (milli_secs % 1000) * 1000000L;
  if(ts->tv_nsec >= 1000000000L)
  {
      ts->tv_sec++;
      ts->tv_nsec -= 1000000000L;
  }
}

ion_err_t ion_timer_init(ion_timer_handle *timer)
{
  ion_err_t ret = ion_err_unspecified;
  ion_tmr_ctx *handle = NULL;

  do
  {
    if(timer == NULL)
    {
      ret = ion_err_invalid_arg;
    }
    *timer = NULL;
    handle = (ion_tmr_ctx *)calloc(1, sizeof(ion_tmr_ctx));
    if(handle == NULL)
    {
      ret = ion_err_mem_error;
      break;
    }
    handle->magic = _ION_TMR_MAGIC_KEY;
    *timer = handle;
    ret = ion_err_none;
  } 
  while(0);
  if(ret != ion_err_none)
  {
    if(handle)
    {
      free(handle);
    }
  }
  return ret;
}

ion_err_t ion_timer_sleep(ion_timer_handle timer, long ms)
{
  ion_err_t ret = ion_err_unspecified;
  ion_tmr_ctx *handle = NULL;
  struct timespec ts;

  do
  {
    if(timer == NULL)
    {
      ret = ion_err_invalid_arg;
      break;
    }
    handle = (ion_tmr_ctx*)timer;
    if(handle->magic != _ION_TMR_MAGIC_KEY)
    {
      ret = ion_err_invalid_hnd;
      break;
    }
    ts = _ion_timer_ms_to_timespec(ms);
    nanosleep(&ts, NULL);
    ret = ion_err_none;
  } 
  while(0);
  return ret;
}

ion_err_t ion_timer_set_timeout(ion_timer_handle timer, long ms)
{
  ion_err_t ret = ion_err_unspecified;
  ion_tmr_ctx *handle = NULL;
  struct timespec ts;

  do
  {
    if(timer == NULL)
    {
      ret = ion_err_invalid_arg;
      break;
    }
    handle = (ion_tmr_ctx*)timer;
    if(handle->magic != _ION_TMR_MAGIC_KEY)
    {
      ret = ion_err_invalid_hnd;
      break;
    }
    _ion_timer_deadline_from_ms(ms, &ts);
    handle->expirytime_ms = _ion_timer_timespec_to_ms(&ts);
    handle->settime_ms = now_ms();
    handle->expired = ion_false;
    ret = ion_err_none;
  } 
  while(0);
  return ret;
}


ion_err_t ion_timer_is_expired(ion_timer_handle timer)
{
  ion_err_t ret = ion_err_unspecified;
  ion_tmr_ctx *handle = NULL;
  do
  {
    if(timer == NULL)
    {
      ret = ion_err_invalid_arg;
      break;
    }
    handle = (ion_tmr_ctx*)timer;
    if(handle->magic != _ION_TMR_MAGIC_KEY)
    {
      ret = ion_err_invalid_hnd;
      break;
    }

    if(handle->expired)
    {
      ret = ion_timer_err_expired;
      break;
    }
    long current = now_ms();
    if(handle->expirytime_ms <=current)
    {
      handle->expired = 1;
      ret = ion_timer_err_expired;
    } 
  } 
  while (0);
  return ret;
}

ion_err_t ion_timer_get_timeleft(ion_timer_handle timer, long *timeleft_ms)
{
  ion_err_t ret = ion_false;
  ion_tmr_ctx *handle = NULL;
  long current_ms; 

  do
  {
    if((timer == NULL) || (timeleft_ms == NULL))
    {
      ret = ion_err_invalid_arg;
      break;
    }
    handle = (ion_tmr_ctx*)timer;
    if(handle->magic != _ION_TMR_MAGIC_KEY)
    {
      ret = ion_err_invalid_hnd;
      break;
    }

    if(handle->expired)
    {
      *timeleft_ms = 0;
      ret = ion_timer_err_expired;
      break;
    }

    current_ms= now_ms();
    if(handle->expirytime_ms <=current_ms)
    {
      handle->expired = 1;
      *timeleft_ms = 0;
      ret = ion_timer_err_expired;
      break;
    }
    *timeleft_ms = handle->expirytime_ms - current_ms;
    ret = ion_err_none;
  } 
  while (0);
  return ret;
}


ion_err_t ion_timer_deinit(ion_timer_handle *timer)
{
  ion_err_t ret = ion_false;
  ion_tmr_ctx *handle = NULL;
  
  do
  {
    if((timer == NULL) || (*timer == NULL))
    {
      ret = ion_err_invalid_arg;
      break;
    }
    handle = (ion_tmr_ctx*)(*timer);
    if(handle->magic != _ION_TMR_MAGIC_KEY)
    {
      ret = ion_err_invalid_hnd;
      break;
    }
    handle->magic =0;
    free(handle);
    *timer = NULL;
    ret = ion_err_none; 
  } 
  while(0);
  return ret;
}
