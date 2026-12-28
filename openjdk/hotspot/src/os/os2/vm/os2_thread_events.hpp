#ifndef OS_OS2_VM_OS2_THREAD_EVENTS_HPP
#define OS_OS2_VM_OS2_THREAD_EVENTS_HPP

class OSThread;

bool os2_native_core_enabled();
bool os2_attached_stack_bounds(address& stack_base, size_t& stack_size);
bool os2_create_interrupt_event(OSThread* thread);
void os2_close_interrupt_event(OSThread* thread);
void os2_post_interrupt(OSThread* thread);
bool os2_interrupted(OSThread* thread, bool clear);
int os2_wait_for_interrupt(OSThread* thread, unsigned long timeout);

bool os2_create_vm_completion(bool join_odin_thread);
void os2_signal_vm_completion(bool join_odin_thread);
void os2_wait_for_vm_completion(bool join_odin_thread);
void os2_close_vm_completion();

#endif
