#ifndef ION_TYPES_H
#define ION_TYPES_H

typedef signed int ion_err_t;

typedef enum
{
  /* Common Error Codes */
  ion_err_none                  = 0,
  ion_err_invalid_arg           = -1,
  ion_err_mem_error             = -2,
  ion_err_invalid_hnd           = -3,
  ion_err_unspecified           = -10,

  /* Mutex Module Error Codes */
  ion_mutex_err_operation       = -11, /* mutex specifically called operation failed */
  ion_mutex_err_deadlock        = -12, /* mutex is already locked by the calling thread */
  ion_mutex_err_resource_busy   = -13, /* mutex currently locked */
  
  /* Task Module Error Codes */
  ion_task_err_operation          = -21,
  ion_task_err_invalid_stacksize  = -22,
  ion_task_err_already_running    = -23,
  ion_task_err_not_running        = -24,
  ion_task_err_busy               = -25,
  ion_task_err_task_max           = -26,

  /* Event Module Error codes */
  ion_event_err_operation        = -31,
  ion_event_err_timeout          = -32,

  /* Timer[sync] Module Error codes */
  ion_timer_err_expired         = -41,
}ion_err_codes;

typedef enum
{
  ion_false=0,
  ion_true =1
}ion_boolean;


#endif /* ION_TYPES_H */