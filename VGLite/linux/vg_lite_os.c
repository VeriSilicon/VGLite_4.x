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

#include "stdlib.h"
#include "stdio.h"
#include "vg_lite.h"
#if VG_3D_ENABLE
#include <sys/ioctl.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <stdint.h>
#include "vg3d_shared.h"

typedef struct
{
    vg_lite_uint64_t InputBuffer;
    vg_lite_uint64_t InputBufferSize;
    vg_lite_uint64_t OutputBuffer;
    vg_lite_uint64_t OutputBufferSize;
} vg_lite_driver_args_t;

static int vg_lite_dev_fd = -1;
#endif

vg_lite_pointer vg_lite_os_malloc(size_t size)
{
    return malloc(size);
}

vg_lite_void vg_lite_os_free(vg_lite_pointer memory)
{
    free(memory);
}

vg_lite_int32_t vg_lite_os_fseek(FILE* Stream, long Offset, vg_lite_int32_t Origin)
{
    int value = 0;
    value     = fseek(Stream, Offset, Origin);
    return value;
}

FILE* vg_lite_os_fopen(vg_lite_char const* FileName, vg_lite_char const* Mode)
{
    FILE* file;
    file = fopen(FileName, Mode);
    return file;
}

long vg_lite_os_ftell(FILE* Stream)
{
    long value;
    value = ftell(Stream);
    return value;
}

size_t vg_lite_os_fread(vg_lite_pointer Buffer, size_t ElementSize, size_t ElementCount, FILE* Stream)
{
    size_t value;
    value = fread(Buffer, ElementSize, ElementCount, Stream);
    return value;
}

size_t vg_lite_os_fwrite(vg_lite_void const* Buffer, size_t ElementSize, size_t ElementCount, FILE* Stream)
{
    size_t value;
    value = fwrite(Buffer, ElementSize, ElementCount, Stream);
    return value;
}

vg_lite_int32_t vg_lite_os_fclose(FILE* Stream)
{
    int value;
    value = fclose(Stream);
    return value;
}

vg_lite_int32_t vg_lite_os_fflush(FILE* Stream)
{
    int value;
    value = fflush(Stream);
    return value;
}

#if VG_3D_ENABLE
static vg_lite_error_t open_device(void)
{
    if (vg_lite_dev_fd >= 0)
        return VG_LITE_SUCCESS;

    vg_lite_dev_fd = open("/dev/vg3d", O_RDWR);

    return (vg_lite_dev_fd >= 0) ? VG_LITE_SUCCESS : VG_LITE_GENERIC_IO;
}

static vg_lite_error_t do_ioctl(vg_lite_uint32_t ioctl_code, GCS_IOCTL_INTERFACE* iface, vg_lite_uint32_t size)
{
    vg_lite_driver_args_t args;

    if (open_device() != VG_LITE_SUCCESS)
        return VG_LITE_GENERIC_IO;

    args.InputBuffer      = (gct_uint64)(gct_uint_ptr)iface;
    args.InputBufferSize  = size;
    args.OutputBuffer     = (gct_uint64)(gct_uint_ptr)iface;
    args.OutputBufferSize = size;

    while (ioctl(vg_lite_dev_fd, ioctl_code, &args) < 0) {
        if (errno != EINTR)
            return VG_LITE_GENERIC_IO;
    }

    /* Map kernel status to vg_lite_error_t (both use 0 = success). */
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
    GCS_IOCTL_INTERFACE iface = { 0 };
    vg_lite_error_t     error;

    iface.command                    = GCV_CMD_USER_SIGNAL;
    iface.u.user_signal.command      = GCV_CMD_USER_SIGNAL_CREATE;
    iface.u.user_signal.manual_reset = manual_reset;

    error = do_ioctl(IOCTL_GCHAL_INTERFACE, &iface, sizeof(iface));
    if (error == VG_LITE_SUCCESS)
        *signal = (gct_pointer)(gct_uint_ptr)iface.u.user_signal.id;
    return error;
}

vg_lite_error_t vg_lite_os_destroy_signal(vg_lite_pointer signal)
{
    GCS_IOCTL_INTERFACE iface = { 0 };

    iface.command               = GCV_CMD_USER_SIGNAL;
    iface.u.user_signal.command = GCV_CMD_USER_SIGNAL_DESTROY;
    iface.u.user_signal.id      = (gct_uint32)(gct_uint_ptr)signal;

    return do_ioctl(IOCTL_GCHAL_INTERFACE, &iface, sizeof(iface));
}

vg_lite_error_t vg_lite_os_signal(vg_lite_pointer signal, vg_lite_bool_t state)
{
    GCS_IOCTL_INTERFACE iface = { 0 };

    iface.command               = GCV_CMD_USER_SIGNAL;
    iface.u.user_signal.command = GCV_CMD_USER_SIGNAL_SIGNAL;
    iface.u.user_signal.id      = (gct_uint32)(gct_uint_ptr)signal;
    iface.u.user_signal.state   = state;

    return do_ioctl(IOCTL_GCHAL_INTERFACE, &iface, sizeof(iface));
}

vg_lite_error_t vg_lite_os_wait_signal(vg_lite_pointer signal, vg_lite_uint32_t timeout_ms)
{
    GCS_IOCTL_INTERFACE iface = { 0 };

    iface.command               = GCV_CMD_USER_SIGNAL;
    iface.u.user_signal.command = GCV_CMD_USER_SIGNAL_WAIT;
    iface.u.user_signal.id      = (gct_uint32)(gct_uint_ptr)signal;
    iface.u.user_signal.wait    = timeout_ms;

    return do_ioctl(IOCTL_GCHAL_INTERFACE, &iface, sizeof(iface));
}
#endif
