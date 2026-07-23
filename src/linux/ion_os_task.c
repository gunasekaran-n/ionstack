/*
Design:
Used global mutex to prevent new APIs from entering while deinit is executing

Note:
No thread keeps a copied ion_task_handle and calls APIs after deinit.

ToDo:
1. race during global mutex initialisation must be handled.- done through module init operation
2. implement reference count logic for better handling of object lifetime managemnet.

*/

#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <errno.h>
#include <string.h>

#include "ion_types.h"
#include "ion_os_mutex.h"
#include "ion_os_task.h"

#define _ION_TSK_NAME_LEN     8
#define _ION_TSK_MAGIC_KEY    0x54534B /*TSK*/


static ion_mutex_handle global_task_mtx = NULL;

/* task context */
typedef struct 
{
  unsigned int magic;
  pthread_t tsk_id;
  pthread_attr_t tsk_attr;
  ion_mutex_handle tsk_mtx;
  unsigned int tsk_stack_size;
  unsigned int tsk_priority;
  ion_task_entry tsk_entry;
  void *userdata;
  ion_task_st tsk_state;
  char tsk_name[_ION_TSK_NAME_LEN+1];
}ion_tsk_ctx;


/* global critical section - mutex lock */
static ion_boolean _enter_critical_taskG()
{
  ion_err_t ret = ion_err_unspecified;
  ret = ion_mutex_lock( global_task_mtx);
  return (ret == ion_err_none) ? ion_true : ion_false;
}

/* global critical section - mutex unlock */
static ion_boolean _exit_critical_taskG()
{
  ion_err_t ret = ion_err_unspecified;
  ret = ion_mutex_unlock( global_task_mtx);
  return (ret == ion_err_none) ? ion_true : ion_false;
}

/* handler critical section - mutex lock */
static ion_boolean _enter_critical_taskH(ion_mutex_handle task_mtx)
{
  ion_err_t ret = ion_err_unspecified;
  ret = ion_mutex_lock( task_mtx);
  return (ret == ion_err_none) ? ion_true : ion_false;
}

/* handler critical section - mutex unlock */
static ion_boolean _exit_critical_taskH(ion_mutex_handle task_mtx)
{
  ion_err_t ret = ion_err_unspecified;
  ret = ion_mutex_unlock( task_mtx);
  return (ret == ion_err_none) ? ion_true : ion_false;
}

/* inbuilt handler task entry function */
static void *_ion_task_entry( void *args )
{
  ion_tsk_ctx *handle = NULL;
  ion_task_info_t tsk_info;

  if(args)
  {
    handle = (ion_tsk_ctx *)args;
    tsk_info.task = args;
    tsk_info.userdata = handle->userdata;

    _enter_critical_taskH(handle->tsk_mtx);
    handle->tsk_state =ion_task_st_running;
    _exit_critical_taskH(handle->tsk_mtx);

    handle->tsk_entry(tsk_info);

    _enter_critical_taskH(handle->tsk_mtx);
    handle->tsk_state =ion_task_st_idle;
    _exit_critical_taskH(handle->tsk_mtx);
  }
  return NULL;
}

ion_err_t ion_task_module_init()
{
  ion_err_t ret = ion_err_unspecified;
  if(global_task_mtx == NULL)
  { 
    ret = ion_mutex_init(&global_task_mtx, 0);
    if(ret != ion_err_none)
    {
      ret = ion_task_err_operation;
      
    }
    else
    {
      ret = ion_err_none;
    }
  }
  else
  {
    /* alrady initialised */
    ret = ion_err_none;
  }
  return ret;
}

ion_err_t ion_task_init(ion_task_handle *task, char *task_name, unsigned int stack_size, 
                        unsigned int priority, ion_task_entry task_entry, void *user_data)
{
  ion_err_t ret = ion_err_unspecified;
  ion_tsk_ctx *handle = NULL;
  ion_boolean pthread_attr_initialised = 0;
  int plat_err = -1;
  do
  {
    if(global_task_mtx == NULL)
    {
      ret = ion_mutex_init(&global_task_mtx, 0);
      if(ret != ion_err_none)
      {
        ret = ion_task_err_operation;
        break;
      }
    }

    if((task == NULL) || (task_name == NULL) || (strlen(task_name) <= 0) || 
       (strlen(task_name) >= _ION_TSK_NAME_LEN) || (stack_size <=0) || (task_entry == NULL))
    {
      ret = ion_err_invalid_arg;
      break;
    }

    *task = NULL;
    handle = (ion_tsk_ctx *)calloc(1, sizeof(ion_tsk_ctx));
    if(handle == NULL)
    {
      ret = ion_err_mem_error;
      break;
    }
    
    /* runs in default linux scheduling policy - SCHED_OTHER*/
    /* runs in default linux scheduling priority - 0 */
    handle->tsk_priority = priority;
    handle->tsk_stack_size = stack_size;
    strncpy(handle->tsk_name, task_name, _ION_TSK_NAME_LEN);
    handle->tsk_name[_ION_TSK_NAME_LEN] = '\0';
    handle->tsk_entry = task_entry;
    handle->userdata = user_data;
    handle->tsk_state = ion_task_st_idle;
    handle->magic = _ION_TSK_MAGIC_KEY;

    ret = ion_mutex_init(&handle->tsk_mtx, 0);
    if(ret != ion_err_none)
    {
      ret = ion_task_err_operation;
      break;
    }

    plat_err = pthread_attr_init(&handle->tsk_attr);
    if(plat_err != 0)
    {
      ret = ion_task_err_operation;
      break;
    }
    pthread_attr_initialised = 1;
    plat_err = pthread_attr_setdetachstate(&handle->tsk_attr, PTHREAD_CREATE_DETACHED);
    if(plat_err != 0)
    {
      ret = ion_task_err_operation;
      break;
    }
    plat_err = pthread_attr_setstacksize(&handle->tsk_attr, handle->tsk_stack_size);
    if(plat_err != 0)
    {
      ret = ion_task_err_invalid_stacksize;
      break;
    }
    
    *task = handle;
    ret = ion_err_none;
  } 
  while(0);
  /* Clean up resources on err cases */
  if( ret != ion_err_none )
  {
    if( handle)
    {
      if(pthread_attr_initialised)
      {
        pthread_attr_destroy(&handle->tsk_attr);
      }
      if(handle->tsk_mtx)
      {
        ion_mutex_deinit(&handle->tsk_mtx);
      }
      free(handle);  
    }
  }
  return ret;
}

ion_err_t ion_task_start(ion_task_handle task)
{
  ion_err_t ret = ion_err_unspecified;
  ion_tsk_ctx *handle = NULL;
  int plat_err = -1;
  ion_boolean enteredcriticalH = 0;
  ion_boolean enteredcriticalG = 0;

  do
  {
    if(task == NULL)
    {
      ret = ion_err_invalid_arg;
      break;
    }
    
    ret = ion_task_err_operation;
    if( _enter_critical_taskG())
    {
      enteredcriticalG = 1;
      handle = (ion_tsk_ctx*)task;
      if(handle->magic != _ION_TSK_MAGIC_KEY)
      {
        ret = ion_err_invalid_hnd;
        break;        
      }
      if(_enter_critical_taskH(handle->tsk_mtx))
      {
        _exit_critical_taskG();
        enteredcriticalG = 0;
        enteredcriticalH = 1;
        if(handle->tsk_state == ion_task_st_running || handle->tsk_state == ion_task_st_started)
        {
          ret = ion_task_err_already_running;
          break;
        }

        plat_err = pthread_create(&handle->tsk_id, &handle->tsk_attr, &_ion_task_entry, task );
        if(plat_err != 0)
        {
          handle->tsk_state = ion_task_st_idle;
          if(plat_err == EAGAIN)
          {
            ret = ion_task_err_task_max;
          }
          else
          {
            ret = ion_task_err_operation;
          }
          break;
        }

        handle->tsk_state = ion_task_st_started;
        ret = ion_err_none;
      }
    }
  } 
  while (0);
  if(enteredcriticalH)
  {
    _exit_critical_taskH(handle->tsk_mtx);
  }
  if(enteredcriticalG)
  {
    _exit_critical_taskG();
  }
  return ret;
}

ion_task_st ion_task_getstate(ion_task_handle task)
{
  ion_task_st ret = ion_task_st_unknown;
  ion_tsk_ctx *handle = NULL;
  ion_boolean enteredcriticalH = 0;
  ion_boolean enteredcriticalG = 0;
  do
  {
    if(task == NULL)
    {
      break;
    }

    if( _enter_critical_taskG())
    {
      enteredcriticalG=1;
      handle = (ion_tsk_ctx*)task;
      if(handle->magic != _ION_TSK_MAGIC_KEY)
      {
        break;        
      }
      if(_enter_critical_taskH(handle->tsk_mtx))
      {
        _exit_critical_taskG();
        enteredcriticalH = 1;
        enteredcriticalG = 0;
        ret = handle->tsk_state;
      }
    }
  } 
  while (0);
  if(enteredcriticalH)
  {
   _exit_critical_taskH(handle->tsk_mtx);
  }
  if(enteredcriticalG)
  {
   _exit_critical_taskG();
  }
  return ret;
}

ion_boolean ion_task_continue(ion_task_handle task)
{
  unsigned char ret = 0;
  ion_tsk_ctx *handle = NULL;
  ion_boolean enteredcriticalH = 0;
  ion_boolean enteredcriticalG = 0;
  do
  {
    if(task == NULL)
    {
      break;
    }
    if(_enter_critical_taskG())
    {
      enteredcriticalG = 1;
      handle = (ion_tsk_ctx*)task;
      if(handle->magic != _ION_TSK_MAGIC_KEY)
      {
        break;        
      }
      if(_enter_critical_taskH(handle->tsk_mtx))
      {
        _exit_critical_taskG();
        enteredcriticalH = 1;
        enteredcriticalG = 0;
        if(handle->tsk_state != ion_task_st_stopping)
        {
          ret = 1;
        }
      }
    }  
  } 
  while (0);
  if(enteredcriticalH)
  {
    _exit_critical_taskH(handle->tsk_mtx);
  }
  if(enteredcriticalG)
  {
    _exit_critical_taskG();
  }
  return ret;
}

ion_err_t ion_task_stop(ion_task_handle task)
{
  ion_err_t ret = ion_err_unspecified;
  ion_tsk_ctx *handle = NULL;
  ion_boolean enteredcriticalH = 0;
  ion_boolean enteredcriticalG = 0;
  do
  {
    if(task == NULL)
    {
      ret = ion_err_invalid_arg;
      break;
    }

    ret = ion_task_err_operation;
    if(_enter_critical_taskG())
    {
      enteredcriticalG = 1;
      handle = (ion_tsk_ctx*)task;
      if(handle->magic != _ION_TSK_MAGIC_KEY)
      {
        ret = ion_err_invalid_hnd;
        break;        
      }
      if(_enter_critical_taskH(handle->tsk_mtx))
      {
        _exit_critical_taskG();
        enteredcriticalH = 1;
        enteredcriticalG = 0;
        handle->tsk_state = ion_task_st_stopping;
        ret = ion_err_none; 
      }
    }
  } 
  while (0);
  if(enteredcriticalH)
  {
    _exit_critical_taskH(handle->tsk_mtx);
  }
  if(enteredcriticalG)
  {
    _exit_critical_taskG();
  }
  return ret;
}


ion_err_t ion_task_deinit(ion_task_handle *task)
{
  ion_err_t ret = ion_err_unspecified;
  ion_tsk_ctx *handle = NULL;
  ion_boolean enteredcriticalH =0;
  ion_boolean enteredcriticalG =0;
  do
  {
    if( (task == NULL) || (*task == NULL) )
    {
      ret = ion_err_invalid_arg;
      break;
    }
    ret = ion_task_err_operation;
    
    if(_enter_critical_taskG())
    {
      enteredcriticalG = 1;
      handle = (ion_tsk_ctx*)(*task);
      if(handle->magic != _ION_TSK_MAGIC_KEY)
      {
        ret = ion_err_invalid_hnd;
        break;        
      }
      if(_enter_critical_taskH(handle->tsk_mtx))
      {
        enteredcriticalH = 1;
        if( handle->tsk_state != ion_task_st_idle)
        {
          ret = ion_task_err_busy;
          break;  
        }    
        pthread_attr_destroy(&handle->tsk_attr);
        
        _exit_critical_taskH(handle->tsk_mtx);
        enteredcriticalH = 0;
        ion_mutex_deinit(&handle->tsk_mtx);
        
        handle->magic = 0;
        free(handle);
        *task = NULL;

        ret = ion_err_none;
      }
    }
  } 
  while(0);
  if(ret != ion_err_none)
  {
    if(enteredcriticalH)
    {
      _exit_critical_taskH(handle->tsk_mtx);
    }
  }
  if(enteredcriticalG)
  {
    _exit_critical_taskG();
  }
  return ret;
}
