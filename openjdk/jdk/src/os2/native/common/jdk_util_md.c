/*
 * Copyright (c) 2004, 2005, Oracle and/or its affiliates. All rights reserved.
 * DO NOT ALTER OR REMOVE COPYRIGHT NOTICES OR THIS FILE HEADER.
 *
 * This code is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License version 2 only, as
 * published by the Free Software Foundation.  Oracle designates this
 * particular file as subject to the "Classpath" exception as provided
 * by Oracle in the LICENSE file that accompanied this code.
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
 * Please contact Oracle, 500 Oracle Parkway, Redwood Shores, CA 94065 USA
 * or visit www.oracle.com if you need additional information or have any
 * questions.
 */

#define INCL_DOSERRORS
#define INCL_DOSMODULEMGR
#include <os2.h>
#include "jdk_util.h"

static HMODULE jvm_module(void) {
    HMODULE module;
    ULONG object, offset;
    char path[CCHMAXPATH];

    /* Follow java.dll's existing LX binding rather than a module-name lookup. */
    if (DosQueryModFromEIP(&module, &object, sizeof(path), path, &offset,
                          (ULONG) &JVM_GetInterfaceVersion) != NO_ERROR) {
        return 0;
    }
    return module;
}

int JDK_InitJvmHandle() {
    return jvm_module() != 0;
}

void* JDK_FindJvmEntry(const char* name) {
    HMODULE module = jvm_module();
    PFN entry;
    if (module == 0 || name == NULL ||
        DosQueryProcAddr(module, 0, (PCSZ) name, &entry) != NO_ERROR) {
        return NULL;
    }
    return (void*) entry;
}
