.global sys_brk
.global sys_mmap
.global sys_munmap
.global sys_mremap
.global sys_write
.global atomic_spinlock_lock
.global atomic_spinlock_unlock

.text

# sys_brk (syscall 12)
sys_brk:
    movq $12, %rax
    syscall
    ret

# sys_mmap (syscall 9)
sys_mmap:
    movq %rcx, %r10         
    movq $9, %rax
    syscall
    ret

# sys_munmap (syscall 11)
sys_munmap:
    movq $11, %rax
    syscall
    ret

# sys_mremap (syscall 25)
# rdi: old_addr, rsi: old_size, rdx: new_size, r10: flags
sys_mremap:
    movq %rcx, %r10         
    movq $25, %rax
    syscall
    ret

# sys_write (syscall 1)
# rdi: fd, rsi: buf, rdx: count
sys_write:
    movq $1, %rax
    syscall
    ret

# atomic_spinlock_lock
# rdi: pointer to lock (int*)
atomic_spinlock_lock:
.Lloop:
    lock btsl $0, (%rdi)    
    jnc .Lout               
.Lpause:
    pause                   
    cmpl $0, (%rdi)         
    jne .Lpause             
    jmp .Lloop              
.Lout:
    ret

# atomic_spinlock_unlock
# rdi: pointer to lock (int*)
atomic_spinlock_unlock:
    movl $0, (%rdi)         
    ret
