/****************************************************************************
*
*    The MIT License (MIT)
*
*    Copyright (c) 2014 - 2026 Vivante Corporation
*
*    Permission is hereby granted, free of charge, to any person obtaining a
*    copy of this software and associated documentation files (the "Software"),
*    to deal in the Software without restriction, including without limitation
*    the rights to use, copy, modify, merge, publish, distribute, sublicense,
*    and/or sell copies of the Software, and to permit persons to whom the
*    Software is furnished to do so, subject to the following conditions:
*
*    The above copyright notice and this permission notice shall be included in
*    all copies or substantial portions of the Software.
*
*    THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
*    IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
*    FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
*    AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
*    LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
*    FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER
*    DEALINGS IN THE SOFTWARE.
*
*****************************************************************************/

#include "FreeRTOS.h"
#include "vg_lite.h"
#if VG_3D_ENABLE
#include "semphr.h"
#include <stdint.h>
#include "vg3d_shared.h"
#include "vg_lite_context.h"

typedef struct
{
    vg_lite_uint64_t InputBuffer;
    vg_lite_uint64_t InputBufferSize;
    vg_lite_uint64_t OutputBuffer;
    vg_lite_uint64_t OutputBufferSize;
} vg_lite_driver_args_t;
#endif

vg_lite_pointer vg_lite_os_malloc(size_t size)
{
    return pvPortMalloc(size);
}

vg_lite_void vg_lite_os_free(vg_lite_pointer memory)
{
    vPortFree(memory);
}

#if VG_3D_ENABLE
static vg_lite_error_t do_ioctl(vg_lite_uint32_t ioctl_code, GCS_IOCTL_INTERFACE* iface, vg_lite_uint32_t size)
{
    vg_lite_driver_args_t args;

    args.InputBuffer      = (gct_uint64)(gct_uint_ptr)iface;
    args.InputBufferSize  = size;
    args.OutputBuffer     = (gct_uint64)(gct_uint_ptr)iface;
    args.OutputBufferSize = size;

    if (gpu_ioctl(ioctl_code, &args) != GCV_STATUS_OK)
        return VG_LITE_GENERIC_IO;

    if (iface->status == GCV_STATUS_TIMEOUT)
        return VG_LITE_TIMEOUT;
    return (vg_lite_error_t)iface->status;
}

vg_lite_error_t vg_lite_os_device_control(vg_lite_pointer iface, vg_lite_uint32_t iface_size)
{
    return do_ioctl(VG_LITE_IOCTL, (GCS_IOCTL_INTERFACE*)iface, iface_size);
}

vg_lite_error_t vg_lite_os_create_signal(vg_lite_bool_t manual_reset, vg_lite_pointer* signal)
{
    SemaphoreHandle_t sem = xSemaphoreCreateCounting(1, 0);
    if (sem == NULL)
        return VG_LITE_OUT_OF_MEMORY;
    *signal = (vg_lite_pointer)sem;
    return VG_LITE_SUCCESS;
}

vg_lite_error_t vg_lite_os_destroy_signal(vg_lite_pointer signal)
{
    vSemaphoreDelete((SemaphoreHandle_t)signal);
    return VG_LITE_SUCCESS;
}

vg_lite_error_t vg_lite_os_signal(vg_lite_pointer signal, vg_lite_bool_t state)
{
    if (state) {
        if (xSemaphoreGive((SemaphoreHandle_t)signal) != pdTRUE)
            return VG_LITE_INVALID_ARGUMENT;
    }
    else {
        /* Clear by draining any pending count. */
        xSemaphoreTake((SemaphoreHandle_t)signal, 0);
    }
    return VG_LITE_SUCCESS;
}

vg_lite_error_t vg_lite_os_wait_signal(vg_lite_pointer signal, vg_lite_uint32_t timeout_ms)
{
    TickType_t ticks = (timeout_ms == VG_LITE_INFINITE) ? portMAX_DELAY : pdMS_TO_TICKS(timeout_ms);
    if (xSemaphoreTake((SemaphoreHandle_t)signal, ticks) != pdTRUE)
        return VG_LITE_TIMEOUT;
}
#endif