#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <pthread.h>
#include <errno.h>
#include <stdatomic.h>
#include <time.h>

#include "ion_types.h"
#include "ion_os_mutex.h"


#define _ION_MTX_MAGIC_KEY    0X4D5458 /*MTX*/

/* Linux Mutex Context */
typedef struct
{
  unsigned int magic;
  pthread_mutex_t mtx;
  int mtx_type;
}ion_mtx_ctx;

/*
IGNORE: type parameter for now, will implement later
*/
ion_err_t ion_mutex_init(ion_mutex_handle *mutex, ion_mutex_type_t type)
{
  ion_err_t ret = ion_err_unspecified;
  ion_mtx_ctx *mtx_handle = NULL;
  do
  {
    if(mutex == NULL)
    {
      ret = ion_err_invalid_arg;
      break;
    }
    *mutex = NULL;
    mtx_handle = (ion_mtx_ctx *)calloc(1, sizeof(ion_mtx_ctx));
    if(mtx_handle == NULL)
    {
      ret = ion_err_mem_error;
      break;
    }
    /* No need to check return value as this function return alwys 0 */
    pthread_mutex_init( &(mtx_handle->mtx), NULL);
    mtx_handle->mtx_type = ion_mutex_type_normal;
    mtx_handle->magic = _ION_MTX_MAGIC_KEY;
    *mutex = mtx_handle;
    ret = ion_err_none;
  }
  while (0);
  return ret;
}

ion_err_t ion_mutex_lock(ion_mutex_handle mutex)
{
  ion_err_t ret = ion_err_unspecified;
  int plat_err = -1;
  ion_mtx_ctx *mtx_handle = NULL;
  do
  {
    if(mutex == NULL)
    {
      ret = ion_err_invalid_arg;
      break;
    }
    mtx_handle = (ion_mtx_ctx *)mutex;
    if(mtx_handle->magic != _ION_MTX_MAGIC_KEY)
    {
      ret = ion_err_invalid_hnd;
      break;        
    }
    plat_err = pthread_mutex_lock( &(mtx_handle->mtx));
    if(plat_err != 0)
    {
      if(plat_err == EDEADLK)
      {
        ret = ion_mutex_err_deadlock;
      }
      else
      {
        ret = ion_mutex_err_operation;
      }
      break;
    }
    ret = ion_err_none;
  } 
  while(0);
  return ret;
}

ion_err_t ion_mutex_unlock(ion_mutex_handle mutex)
{
  ion_err_t ret = ion_err_unspecified;
  int plat_err = -1;
  ion_mtx_ctx *mtx_handle = NULL;
  do
  {
    if(mutex == NULL)
    {
      ret = ion_err_invalid_arg;
      break;
    }
    mtx_handle = (ion_mtx_ctx *)mutex;
    if(mtx_handle->magic != _ION_MTX_MAGIC_KEY)
    {
      ret = ion_err_invalid_hnd;
      break;
    }
    plat_err = pthread_mutex_unlock( &(mtx_handle->mtx));
    if(plat_err != 0)
    {
      ret = ion_mutex_err_operation;
      break;
    }
    ret = ion_err_none;
  } 
  while(0);
  return ret;
}

static void _ion_mutex_conv_timepsec(uint32_t milli_secs,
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

ion_err_t ion_mutex_timedlock(ion_mutex_handle mutex, long milli_secs)
{
  ion_err_t ret = ion_err_unspecified;
  int plat_err = -1;
  ion_mtx_ctx *mtx_handle = NULL;
  struct timespec ts;
  do
  {
    if(mutex == NULL)
    {
      ret = ion_err_invalid_arg;
      break;
    }
    mtx_handle = (ion_mtx_ctx *)mutex;
    if(mtx_handle->magic != _ION_MTX_MAGIC_KEY)
    {
      ret = ion_err_invalid_hnd;
      break;        
    }
    _ion_mutex_conv_timepsec(milli_secs, &ts);
    plat_err = pthread_mutex_timedlock( &(mtx_handle->mtx), &ts);
    if(plat_err != 0)
    {
      ret = ion_mutex_err_operation;
      break;
    }
    ret = ion_err_none;
  } 
  while(0);
  return ret;
}

ion_err_t ion_mutex_trylock(ion_mutex_handle mutex)
{
  ion_err_t ret = ion_err_unspecified;
  int plat_err = -1;
  ion_mtx_ctx *mtx_handle = NULL;
  do
  {
    if(mutex == NULL)
    {
      ret = ion_err_invalid_arg;
      break;
    }
    mtx_handle = (ion_mtx_ctx *)mutex;
    if(mtx_handle->magic != _ION_MTX_MAGIC_KEY)
    {
      ret = ion_err_invalid_hnd;
      break;        
    }
    plat_err = pthread_mutex_trylock( &(mtx_handle->mtx));
    if(plat_err != 0)
    {
      ret = ion_mutex_err_operation;
      break;
    }
    ret = ion_err_none;
  } 
  while(0);
  return ret;
}

ion_err_t ion_mutex_deinit(ion_mutex_handle *mutex)
{
  ion_err_t ret = ion_err_unspecified;
  int plat_err;
  ion_mtx_ctx *mtx_handle = NULL;
  do
  {
    if(mutex == NULL)
    {
      ret = ion_err_invalid_arg;
      break;
    }
    mtx_handle = (ion_mtx_ctx *)(*mutex);
    if(mtx_handle->magic != _ION_MTX_MAGIC_KEY)
    {
      ret = ion_err_invalid_hnd;
      break;        
    }
    plat_err = pthread_mutex_destroy(&(mtx_handle->mtx));
    if(plat_err != 0)
    {
      if(plat_err == EBUSY)
      {
        ret = ion_mutex_err_resource_busy;
      }      
      else
      {
        ret = ion_mutex_err_operation;
      }
      break;
    }
    free(*mutex);
    *mutex = NULL;
    ret = ion_err_none;
  } 
  while(0);
  return ret;
}