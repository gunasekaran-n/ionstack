#ifndef ION_TASK_H
#define ION_TASK_H

/* Opaque ION task handle */
typedef void* ion_task_handle;


typedef enum
{
  ion_task_st_idle     = 0,
  ion_task_st_started  = 1,
  ion_task_st_running  = 2,
  ion_task_st_stopping = 3,
  ion_task_st_unknown  = 4
}ion_task_st;

typedef struct
{
  ion_task_handle task;
  void *userdata;
}ion_task_info_t;

typedef void (*ion_task_entry)(ion_task_info_t task_info);

ion_err_t ion_task_init(ion_task_handle *task, char *task_name, unsigned int stack_size, 
                        unsigned int priority, ion_task_entry task_entry, void *user_data);
ion_err_t ion_task_start(ion_task_handle task);
ion_task_st ion_task_getstate(ion_task_handle task);
ion_boolean ion_task_continue(ion_task_handle task);
ion_err_t ion_task_stop(ion_task_handle task);
ion_err_t ion_task_deinit(ion_task_handle *task);

#endif /* ION_TASK_H */