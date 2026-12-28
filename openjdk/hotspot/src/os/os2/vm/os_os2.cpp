/*
 * Copyright 1997-2010 Sun Microsystems, Inc.  All Rights Reserved.
 * DO NOT ALTER OR REMOVE COPYRIGHT NOTICES OR THIS FILE HEADER.
 *
 * Copyright 2010 netlabs.org. OS/2 Parts.
 *
 * This code is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License version 2 only, as
 * published by the Free Software Foundation.
 *
 * This code is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
 * version 2 for more details (a copy is included in the LICENSE file that
 * accompanied this code).
 *
 * You should have received a copy of the GNU General Public License version
 * 2 along with this work; if not, write to the Free Software Foundation,
 * Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301 USA.
 *
 * Please contact Sun Microsystems, Inc., 4150 Network Circle, Santa Clara,
 * CA 95054 USA or visit www.sun.com if you need additional information or
 * have any questions.
 *
 */

#define INCL_DOSMODULEMGR
#define INCL_DOSPROCESS
#define INCL_DOSPROFILE
#define INCL_DOSMISC
#define INCL_DOSERRORS
#define INCL_DOSSEMAPHORES
namespace os2_native {
#include <os2.h>
static const ULONG indefinite_wait = SEM_INDEFINITE_WAIT;
}
#include "os2_fs.hpp"

// no precompiled headers
#include "prims/jvm.h"
#include "runtime/java.hpp"
#include "orderAccess_os2_x86.inline.hpp"
#include "runtime/os.hpp"
#include "runtime/osThread.hpp"
#include "os2_thread_events.hpp"

// Restore the caller's selector after the native DOS call returns.
#define OS2_DOS_CALL(call) ({ \
    const unsigned short saved_fs = os2_enter_native_fs(); \
    const os2_native::APIRET result = (call); \
    os2_restore_fs(saved_fs); \
    result; \
})

#ifndef OS2_NATIVE_CORE
extern bool os2_set_hybrid_event(void* handle);
extern bool os2_reset_hybrid_event(void* handle);
#endif

#ifdef OS2_NATIVE_CORE
#define DIR KLibcDirectory
#define dirent KLibcDirectoryEntry
#include <dirent.h>
#undef dirent
#undef DIR
#include <errno.h>
#include <sys/time.h>

// Keep the kLIBC stream and its entry type private.
struct OS2Directory {
    KLibcDirectory* stream;
    struct dirent entry;
};

DIR* os::opendir(const char* path) {
    KLibcDirectory* stream = ::opendir(path);
    if (stream == NULL) return NULL;
    OS2Directory* directory = (OS2Directory*)::malloc(sizeof(OS2Directory));
    if (directory == NULL) {
        ::closedir(stream);
        errno = ENOMEM;
        return NULL;
    }
    directory->stream = stream;
    return directory;
}

struct dirent* os::readdir(DIR* dir, struct dirent* unused) {
    const KLibcDirectoryEntry* entry = ::readdir(dir->stream);
    if (entry == NULL) return NULL;
    const size_t length = strlen(entry->d_name);
    if (length >= sizeof(dir->entry.d_name)) {
        errno = ENAMETOOLONG;
        return NULL;
    }
    memcpy(dir->entry.d_name, entry->d_name, length + 1);
    return &dir->entry;
}

int os::closedir(DIR* dir) {
    const int rc = ::closedir(dir->stream);
    ::free(dir);
    return rc;
}

bool os::dir_is_empty(const char* path) {
    DIR* directory = os::opendir(path);
    if (directory == NULL) return true;
    bool empty = true;
    struct dirent* entry;
    while ((entry = os::readdir(directory, NULL)) != NULL) {
        if (strcmp(entry->d_name, ".") != 0 && strcmp(entry->d_name, "..") != 0) {
            empty = false;
            break;
        }
    }
    os::closedir(directory);
    return empty;
}

const char* os::get_temp_directory() {
    const char* path = ::getenv("TMP");
    if (path == NULL || *path == '\0') path = ::getenv("TEMP");
    if (path == NULL || *path == '\0') path = ::getenv("TMPDIR");
    return path == NULL || *path == '\0' ? "." : path;
}

jlong os2_wall_clock_ticks() {
    struct timeval now;
    guarantee(gettimeofday(&now, NULL) == 0, "Could not read the OS/2 wall clock");
    return (jlong)now.tv_sec * 10000000 + (jlong)now.tv_usec * 10;
}
#endif

#define MIN2(x, y) (((x) < (y))? (x) : (y))

#if !defined(COMPILER1) && !defined(COMPILER2)
void* os::dll_load(const char* name, char* ebuf, int ebuflen) {
    os2_native::HMODULE module;
    char failed[CCHMAXPATH] = "";
    os2_native::APIRET rc = os2_native::DosLoadModule((os2_native::PSZ)failed, sizeof(failed),
                                 (os2_native::PCSZ)name, &module);
    if (rc == NO_ERROR) {
        return (void*)module;
    }
    if (ebuf != NULL && ebuflen > 0) {
        failed[sizeof(failed) - 1] = '\0';
        jio_snprintf(ebuf, ebuflen, "DosLoadModule returned %lu for %s",
                     (unsigned long)rc, failed[0] ? failed : name);
        ebuf[ebuflen - 1] = '\0';
    }
    return NULL;
}

void* os::dll_lookup(void* lib, const char* name) {
    os2_native::PFN entry;
    os2_native::APIRET rc = os2_native::DosQueryProcAddr((os2_native::HMODULE)lib, 0,
                                    (os2_native::PCSZ)name, &entry);
    return rc == NO_ERROR ? (void*)entry : NULL;
}

void os::dll_unload(void* lib) {
    os2_native::DosFreeModule((os2_native::HMODULE)lib);
}

int os::allocate_thread_local_storage() {
    os2_native::PULONG slot = NULL;
    const os2_native::APIRET rc = os2_native::DosAllocThreadLocalMemory(1, &slot);
    if (rc != NO_ERROR) {
        char detail[64];
        jio_snprintf(detail, sizeof(detail),
                     "DosAllocThreadLocalMemory returned %lu", (unsigned long)rc);
        vm_exit_during_initialization("Could not allocate HotSpot thread-local storage", detail);
    }
    // Core is x86: the slot address fits in the existing integer TLS key.
    return static_cast<int>(reinterpret_cast<uintptr_t>(slot));
}

void os::free_thread_local_storage(int index) {
    const os2_native::APIRET rc =
        os2_native::DosFreeThreadLocalMemory(reinterpret_cast<os2_native::PULONG>(static_cast<uintptr_t>(index)));
    guarantee(rc == NO_ERROR, "Could not free HotSpot thread-local storage");
}

void os::thread_local_storage_at_put(int index, void* value) {
    volatile uintptr_t* slot =
        reinterpret_cast<volatile uintptr_t*>(static_cast<uintptr_t>(index));
    *slot = reinterpret_cast<uintptr_t>(value);
}

void* os::thread_local_storage_at(int index) {
    if (index == -1) return NULL;
    const volatile uintptr_t* slot =
        reinterpret_cast<const volatile uintptr_t*>(static_cast<uintptr_t>(index));
    return reinterpret_cast<void*>(*slot);
}

os::YieldResult os::NakedYield() {
    // A 1 ms delay lets lower-priority ready threads run too.
    return OS2_DOS_CALL(os2_native::DosSleep(1)) == NO_ERROR ? os::YIELD_SWITCHED : os::YIELD_NONEREADY;
}

void os::yield_all(int attempts) {
    OS2_DOS_CALL(os2_native::DosSleep(1));
}

// Keep the Java interrupt bit and the two event views in the same critical
// section. The Odin event is borrowed by GA5's process-wait implementation.
bool os2_create_interrupt_event(OSThread* thread) {
    os2_native::HEV event;
    os2_native::HMTX mutex;
    if (OS2_DOS_CALL(os2_native::DosCreateEventSem(NULL, &event, 0, FALSE)) != NO_ERROR) {
        return false;
    }
    if (OS2_DOS_CALL(os2_native::DosCreateMutexSem(NULL, &mutex, 0, FALSE)) != NO_ERROR) {
        guarantee(OS2_DOS_CALL(os2_native::DosCloseEventSem(event)) == NO_ERROR, "Could not close interrupt event");
        return false;
    }
    thread->set_native_interrupt(event, mutex);
    return true;
}

void os2_close_interrupt_event(OSThread* thread) {
    guarantee(OS2_DOS_CALL(os2_native::DosCloseMutexSem(thread->interrupt_mutex())) == NO_ERROR,
              "Could not close interrupt mutex");
    guarantee(OS2_DOS_CALL(os2_native::DosCloseEventSem(thread->native_interrupt_event())) == NO_ERROR,
              "Could not close interrupt event");
}

static void lock_interrupt(OSThread* thread) {
    os2_native::APIRET rc;
    do {
        rc = OS2_DOS_CALL(os2_native::DosRequestMutexSem(thread->interrupt_mutex(), os2_native::indefinite_wait));
    } while (rc == ERROR_INTERRUPT);
    guarantee(rc == NO_ERROR, "Could not acquire interrupt mutex");
    __sync_synchronize();
}

static void unlock_interrupt(OSThread* thread) {
    __sync_synchronize();
    guarantee(OS2_DOS_CALL(os2_native::DosReleaseMutexSem(thread->interrupt_mutex())) == NO_ERROR,
              "Could not release interrupt mutex");
}

void os2_post_interrupt(OSThread* thread) {
    lock_interrupt(thread);
    if (!thread->interrupted()) {
        thread->set_interrupted(true);
#ifndef OS2_NATIVE_CORE
        if (thread->interrupt_event() != NULL) {
            // GA5 can wake on the borrowed event without acquiring this mutex.
            __sync_synchronize();
            guarantee(os2_set_hybrid_event(thread->interrupt_event()), "Could not post Odin interrupt event");
        }
#endif
        guarantee(OS2_DOS_CALL(os2_native::DosPostEventSem(thread->native_interrupt_event())) == NO_ERROR,
                  "Could not post native interrupt event");
    }
    unlock_interrupt(thread);
}

bool os2_interrupted(OSThread* thread, bool clear) {
    lock_interrupt(thread);
    const bool interrupted = thread->interrupted();
    if (interrupted && clear) {
        os2_native::ULONG count;
        guarantee(OS2_DOS_CALL(os2_native::DosResetEventSem(thread->native_interrupt_event(), &count)) == NO_ERROR,
                  "Could not reset native interrupt event");
#ifndef OS2_NATIVE_CORE
        if (thread->interrupt_event() != NULL) {
            guarantee(os2_reset_hybrid_event(thread->interrupt_event()), "Could not reset Odin interrupt event");
        }
#endif
        thread->set_interrupted(false);
    }
    unlock_interrupt(thread);
    return interrupted;
}

int os2_wait_for_interrupt(OSThread* thread, unsigned long timeout) {
    const jlong nanos_per_millisecond = 1000000;
    const jlong started = os::javaTimeNanos();
    unsigned long remaining = timeout;
    for (;;) {
        const os2_native::APIRET rc = OS2_DOS_CALL(os2_native::DosWaitEventSem(thread->native_interrupt_event(), remaining));
        if (rc == ERROR_TIMEOUT) return OS_TIMEOUT;
        guarantee(rc == NO_ERROR || rc == ERROR_INTERRUPT,
                  "Could not wait for native interrupt event");
        if (os2_interrupted(thread, true)) return OS_INTRPT;
        const jlong elapsed = (os::javaTimeNanos() - started) / nanos_per_millisecond;
        if (elapsed >= timeout) return OS_TIMEOUT;
        remaining = timeout - elapsed;
    }
}

static os2_native::HEV vm_completion;
static os2_native::TID completing_vm_thread;
static void* vm_image_reference;

extern bool os2_jvm_module_path(char* path, size_t length);

bool os2_create_vm_completion(bool join_odin_thread) {
    if (OS2_DOS_CALL(os2_native::DosCreateEventSem(NULL, &vm_completion, 0, FALSE)) != NO_ERROR) {
        return false;
    }
    if (!join_odin_thread && vm_image_reference == NULL) {
        // A JNI host may release its loader reference after DestroyJavaVM.
        // Keep the final return and the native-to-Java barriers mapped until process exit.
        char path[CCHMAXPATH];
        if (os2_jvm_module_path(path, sizeof(path))) {
            vm_image_reference = os::dll_load(path, NULL, 0);
        }
        if (vm_image_reference == NULL) {
            os2_close_vm_completion();
            return false;
        }
    }
    return true;
}

void os2_signal_vm_completion(bool join_odin_thread) {
    if (join_odin_thread) {
        os2_native::PTIB tib;
        guarantee(OS2_DOS_CALL(os2_native::DosGetInfoBlocks(&tib, NULL)) == NO_ERROR,
                  "Could not identify the terminating VM thread");
        completing_vm_thread = tib->tib_ptib2->tib2_ultid;
    }
    OrderAccess::release();
    guarantee(OS2_DOS_CALL(os2_native::DosPostEventSem(vm_completion)) == NO_ERROR,
              "Could not signal VM thread completion");
}

void os2_wait_for_vm_completion(bool join_odin_thread) {
    os2_native::APIRET rc;
    do {
        rc = OS2_DOS_CALL(os2_native::DosWaitEventSem(vm_completion, os2_native::indefinite_wait));
    } while (rc == ERROR_INTERRUPT);
    guarantee(rc == NO_ERROR, "Could not wait for VM thread completion");
    OrderAccess::acquire();
    if (!join_odin_thread) return;

    // Odin can signal its handle before delivering DLL_THREAD_DETACH.
    // Keep the OSThread and its original handle until OS/2 has joined the worker.
    os2_native::TID tid = completing_vm_thread;
    do {
        rc = OS2_DOS_CALL(os2_native::DosWaitThread(&tid, DCWW_WAIT));
    } while (rc == ERROR_INTERRUPT);
    // The only case with an invalid os2_native::TID here is a worker that already exited
    // after publishing its own os2_native::TID above.
    guarantee(rc == NO_ERROR || rc == ERROR_INVALID_THREADID,
              "Could not join the VM thread");
}

void os2_close_vm_completion() {
    guarantee(OS2_DOS_CALL(os2_native::DosCloseEventSem(vm_completion)) == NO_ERROR,
              "Could not close VM thread completion event");
    vm_completion = 0;
}

#endif

bool os::dll_address_to_library_name(address addr, char* buf,
                                     int buflen, int* offset) {
    os2_native::HMODULE hmod;
    os2_native::ULONG obj, offs;
    os2_native::APIRET arc = OS2_DOS_CALL(os2_native::DosQueryModFromEIP(&hmod, &obj, buflen, buf, &offs,
                                        (os2_native::ULONG)addr));
    if (arc == NO_ERROR) {
    // buf already contains path name
    if (offset) {
          // as the offset is relative to the object (and there is no separate
          // field for the object number to return) we attempt to combine both
          // wildly assuming that there are no more than 256 objects and each is
          // not bigger than 0xFFFFFF bytes in size
          *offset = obj << 24 | offs;
    }
        return true;
    } else {
        if (buf) buf[0] = '\0';
        if (offset) *offset = -1;
        return false;
    }
}

static os2_native::HMODULE jvmHmod = 0;

// check if addr is inside jvm.dll
bool os::address_is_in_vm(address addr) {
    os2_native::HMODULE hmod;
    char buf[CCHMAXPATH];
    os2_native::ULONG obj, offs;
    os2_native::APIRET arc;
    if (jvmHmod == 0) {
        arc = OS2_DOS_CALL(os2_native::DosQueryModFromEIP(&jvmHmod, &obj, sizeof(buf), buf, &offs,
                                 (os2_native::ULONG)&os::address_is_in_vm));
        if (arc != NO_ERROR) {
            assert(false, "Can't find jvm module.");
            return false;
        }
    }

    arc = OS2_DOS_CALL(os2_native::DosQueryModFromEIP(&hmod, &obj, sizeof(buf), buf, &offs, (os2_native::ULONG)addr));
    if (arc != NO_ERROR)
        return false;
    return hmod == jvmHmod;
}

static void find_and_print_module_info(os2_native::QSPTRREC *pPtrRec, os2_native::USHORT hmte,
                                       outputStream *st) {
    os2_native::QSLREC *pLibRec = pPtrRec->pLibRec;
    while (pLibRec) {
        // It happens that for some modules ctObj is > 0 but pbjInfo is
        // NULL. This seems to be an OS/2 FP13 bug. Here is the solution I
        // found in the Odin32 sources (kernel32/winimagepe2lx.cpp):
        if (pLibRec->ctObj > 0 && pLibRec->pObjInfo == NULL) {
            pLibRec->pObjInfo = (os2_native::QSLOBJREC *)
                ((char*) pLibRec
                 + ((sizeof(os2_native::QSLREC)                         /* size of the lib record */
                     + pLibRec->ctImpMod * sizeof(os2_native::USHORT)   /* size of the array of imported modules */
                     + strlen((char*)pLibRec->pName) + 1        /* size of the filename */
                     + 3) & ~3));                               /* the size is align on 4 bytes boundrary */
            pLibRec->pNextRec = (os2_native::PVOID *)((char *)pLibRec->pObjInfo
                                              + sizeof(os2_native::QSLOBJREC) * pLibRec->ctObj);
        }
        if (pLibRec->hmte == hmte) {
            // mark as already walked
            pLibRec->hmte = 0;
            st->print("  %s\n", pLibRec->pName);
            for (os2_native::ULONG i = 0; i < pLibRec->ctObj; ++i) {
                if (pLibRec->pObjInfo[i].oaddr)
                    st->print("    " PTR_FORMAT " - " PTR_FORMAT "\n",
                              pLibRec->pObjInfo[i].oaddr,
                              pLibRec->pObjInfo[i].oaddr +
                              pLibRec->pObjInfo[i].osize);
            }
            // Print imported modules of this module
            os2_native::USHORT *pImpMods = (os2_native::USHORT *)(((os2_native::ULONG) pLibRec) + sizeof(*pLibRec));
            for (os2_native::ULONG i = 0; i < pLibRec->ctImpMod; ++i) {
                find_and_print_module_info(pPtrRec, pImpMods[i], st);
            }
        }
        pLibRec = (os2_native::QSLREC *)pLibRec->pNextRec;
    }
}

void os::print_dll_info(outputStream *st) {
    int pid = os::current_process_id();
    char *buf = (char *)malloc(64 * 1024);
    os2_native::APIRET arc = OS2_DOS_CALL(os2_native::DosQuerySysState(QS_PROCESS | QS_MTE, QS_MTE,
                                      pid, 0, buf, 64 * 1024));
    if (arc != NO_ERROR) {
        assert(false, "DosQuerySysState() failed.");
        return;
    }

    st->print_cr("Dynamic libraries:");

    os2_native::QSPTRREC *pPtrRec = (os2_native::QSPTRREC *)buf;
    os2_native::QSPREC *pProcRec = pPtrRec->pProcRec;
    find_and_print_module_info(pPtrRec, pProcRec->hMte, st);
    if (pProcRec->pLibRec) {
        for (os2_native::USHORT i = 0; i < pProcRec->cLib; ++i) {
            os2_native::USHORT hmte = pProcRec->pLibRec[i];
            find_and_print_module_info(pPtrRec, hmte, st);
        }
    }

    free(buf);
}

julong os::allocatable_physical_memory(julong size) {
    // The primary role of this method on OS/2 is to limit the default maximum
    // Java heap size as the calculations done by Java when defining this limit
    // use fractions of the physical memory but in fact the OS/2 process can
    // allocate much less than the physical memory size of the modern PCs so
    // the allocation will fail very often in -server mode (-client mode limits
    // the physical RAM size to 1G for calculations so it's not a big problem
    // for it; -server mode limits it to 4G which is very problematic taking
    // into account that the default fraction for the heap size is 1/4 -- see
    // below about the maximum private memory block size). Since this method is
    // called after Java has performed its calculations, we correct the limit
    // here.
    //
    // Some details about the process' maximum private memory block size on
    // OS/2:
    //
    // 1. For systems that don't suport high memory (prior to WSeB AFAIR)
    //    the theoretical maximum memory block size is approx. 512M / 2.
    // 2. For systems with high memory support, the theoretical maximum spans
    //    from VIRTUALADDRESSLIMIT / 2 to VIRTUALADDRESSLIMIT / 1.5 or so.
    //    VIRTUALADDRESSLIMIT is 1024M unless it is explicitly specified in
    //    CONFIG.SYS.
    // 3. The real maximum memory block available to Java is somewhat smaller
    //    than the theoretical maximum and it gets decreased each time the
    //    process allocates memory with os2_native::DosAllocMem().
    //
    // A typical situation when Java fails in -server mode is when the
    // theoretical maximum is 1024M (or lower) and the amount of physical RAM
    // is 2G and more. Java will want >=512M in this case for the heap, but the
    // process will have less than 512M available because because some space
    // will be occupied by the system DLLs.
    //
    // We solve this problem by limiting the requested size to the real maximum
    // memory block size (minus some threshold, see below).

    static os2_native::ULONG maxMemBlock = 0;
    if (maxMemBlock == 0) {
        os2_native::ULONG pageSize;
        os2_native::ULONG flags = OBJ_ANY;
        os2_native::APIRET arc;
        arc = OS2_DOS_CALL(os2_native::DosQuerySysInfo(QSV_PAGE_SIZE, QSV_PAGE_SIZE,
                              (os2_native::PVOID)&pageSize, sizeof(os2_native::ULONG)));
        if (arc != NO_ERROR)
            return size;
        // get maximum high memory block size
        arc = OS2_DOS_CALL(os2_native::DosQuerySysInfo(QSV_MAXHPRMEM, QSV_MAXHPRMEM,
                              (os2_native::PVOID)&maxMemBlock, sizeof(os2_native::ULONG)));
        if (arc == ERROR_INVALID_PARAMETER) {
            // high memory is not supported, get maximum low memory block size
            flags &= ~OBJ_ANY;
            arc = OS2_DOS_CALL(os2_native::DosQuerySysInfo(QSV_MAXPRMEM, QSV_MAXPRMEM,
                                  (os2_native::PVOID)&maxMemBlock, sizeof(os2_native::ULONG)));
        }
        if (arc != NO_ERROR)
            return size;
        // maxMemBlock is the maximum memory block available right now. It will
        // decrease by the time when the actual heap allocation takes place. We
        // assume that Java will allocate for non-heap needs (this includes
        // other DLLs it may drag in) no more than 3/10 of the current size.
        // Note that this is quite an arbitrary choice based on some experiments
        // with various VIRTUALADDRESSLIMIT settings. Our mission here is to
        // make java with no explicit -Xmx specification not fail at startup
        // due to "Could not reserve enough space for object heap" error. But
        // even if it fails in some specific configuration, it's always possible
        // to specify the upper limit manually with -Xmx.
        os2_native::ULONG threshold = maxMemBlock * 3 / 10;
        threshold = ((threshold + pageSize - 1) / pageSize) * pageSize;
        maxMemBlock -= threshold;
    }

    return MIN2(size, maxMemBlock);
}

// Extracts the LIBPATH value from CONFIG.SYS and puts it to the environment
// under the JAVA_LIBPATH name unless JAVA_LIBPATH is already set in which
// case the existing value is simply returned.
const char *getLibPath()
{
    const char *libPath = ::getenv("JAVA_LIBPATH");
    if (libPath)
        return libPath;

    os2_native::APIRET arc;
    os2_native::ULONG drive;
    arc = OS2_DOS_CALL(os2_native::DosQuerySysInfo(QSV_BOOT_DRIVE, QSV_BOOT_DRIVE,
                          &drive, sizeof(drive)));
    if (arc != NO_ERROR)
        return NULL;

    char configSys[] = "?:\\CONFIG.SYS";
    *configSys = drive + 'A' - 1;

    FILE *f = fopen(configSys, "r");
    if (!f)
        return NULL;

    char buf[1024];
    char *libPathBuf = NULL;
    while (!feof(f) && !ferror(f)) {
        if (fgets(buf, sizeof(buf), f)) {
            int len = strlen(buf);
            if (libPathBuf) {
                // continuation of the LIBPATH string
                libPathBuf = (char *)realloc(libPathBuf, strlen(libPathBuf) + len + 2);
                if (!libPathBuf)
                    break;
            }
            else if (!strncmp(buf, "LIBPATH", 7)) {
                // beginning of the LIBPATH string
                libPathBuf = (char *)malloc(len + 1 + 5 /*JAVA_*/);
                if (!libPathBuf)
                    break;
                strcpy(libPathBuf, "JAVA_");
            }
            if (libPathBuf) {
                strcat(libPathBuf, buf);
                if (buf[len - 1] == '\n') {
                    // this is the last part, terminate and leave
                    libPathBuf[strlen(libPathBuf) - 1] = '\0';
                    break;
                }
            }
        }
    }

    fclose(f);

    ::putenv(libPathBuf);
    return ::getenv("JAVA_LIBPATH");
}
