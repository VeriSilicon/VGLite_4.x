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

#include "vg_lite_platform.h"
#include "vg_lite_kernel.h"
#include "vg_lite_hal.h"
#include "vg_lite_hw.h"
#if defined(__linux__) && !defined(EMULATOR)
#include <linux/sched.h>
/*#include <asm/uaccess.h>*/
#include <linux/uaccess.h>
#include <linux/version.h>
#include <linux/kernel.h>
#include <linux/pm.h>
#include <linux/suspend.h>
#endif

#if gcdVG_RECORD_HARDWARE_RUNNING_TIME

#ifdef __linux__
#include <linux/jiffies.h>
unsigned long start_time, end_time, timming_flag = 0;
unsigned long period_time, total_time = 0;

#elif defined(FREERTOS)

#ifdef VSI_M33_FREERTOS
#include "dwt_run_time_stats.h"
uint32_t start_time, end_time, total_time = 0, period_time = 0;
uint32_t timming_flag = 0;
#else
#include "FreeRTOS.h"
TickType_t start_time, end_time, total_time = 0, period_time = 0;
uint32_t   timming_flag = 0;
#endif  // VSI_M33_FREERTOS

#else
#include <sys/time.h>
struct timeval start_time, end_time;
unsigned long  period_time, total_time = 0;
#endif

#endif

#define FLEXA_TIMEOUT_STATE                 BIT(21)
#define FLEXA_HANDSHEKE_FAIL_STATE          BIT(22)
#define FLEXA_TIMEOUT                       (BIT(21) | BIT(23) | BIT(25) | BIT(27))
#define FLEXA_OUT_OF_SYNC                   (BIT(22) | BIT(24) | BIT(26) | BIT(28))
#define MIN_TS_SIZE                         (8 << 10)

#if gcdVG_ENABLE_BACKUP_COMMAND
#define STATE_COMMAND(address) (0x30010000 | address)
#define END_COMMAND(interrupt) (0x00000000 | interrupt)
#define SEMAPHORE_COMMAND(id)  (0x10000000 | id)
#define STALL_COMMAND(id)      (0x20000000 | id)

static vg_lite_kernel_context_t global_power_context   = { 0 };
static uint32_t*                power_context_klogical = NULL;
static uint32_t                 state_map_table[4096];
static uint32_t                 backup_command_buffer_physical;
static void*                    backup_command_buffer_klogical;
static uint32_t                 backup_command_buffer_size;
uint32_t                        init_buffer[12];
uint32_t                        is_init;
size_t                          physical_address;
#endif

#if gcdVG_ENABLE_COMMAND_BUFFER_CACHE
static frame_buffer_command_t fb_command_backup = { 0 };
#endif

static int s_reference = 0;

#if gcdVG_ENABLE_DELAY_RESUME
static int delay_resume = 0;
#endif

#if gcdVG_ENABLE_GPU_RESET
static uint32_t gpu_reset_count = 0;
#endif

static vg_lite_error_t do_terminate(vg_lite_kernel_terminate_t* data);
static vg_lite_error_t vg_lite_kernel_vidmem_allocate(uint32_t* bytes, uint32_t flags, vg_lite_vidmem_pool_t pool,
                                                      void** memory, void** kmemory, uint32_t* memory_gpu,
                                                      void** memory_handle);
static vg_lite_error_t vg_lite_kernel_vidmem_free(void* handle);
static void            soft_reset(void);
static vg_lite_error_t do_wait(vg_lite_kernel_wait_t* data);

#if gcdVG_ENABLE_BACKUP_COMMAND
static vg_lite_error_t restore_gpu_state(void);

static vg_lite_error_t restore_init_command(uint32_t physical, uint32_t size)
{
    vg_lite_error_t  error              = VG_LITE_SUCCESS;
    vg_lite_uint32_t total_suspend_time = 0;
    vg_lite_uint32_t suspend_time_limit = 1000;

    /* flush cache. */
    vg_lite_hal_barrier();

    vg_lite_hal_poke(VG_LITE_HW_CMDBUF_ADDRESS, physical);
    vg_lite_hal_poke(VG_LITE_HW_CMDBUF_SIZE, (size + 7) / 8);

    while (!vg_lite_hal_peek(VG_LITE_INTR_STATUS)) {
        vg_lite_hal_delay(2);
        if (total_suspend_time < suspend_time_limit) {
            total_suspend_time += 2;
        }
        else {
            error = VG_LITE_TIMEOUT;
            break;
        }
    }
    vg_lite_hal_delay(2);

    return error;
}
#if gcdVG_ENABLE_GPU_RESET && gcdVG_ENABLE_BACKUP_COMMAND
static vg_lite_error_t execute_command(uint32_t physical, uint32_t size, vg_lite_gpu_reset_type_t reset_type)
{
    vg_lite_kernel_wait_t wait;
    vg_lite_error_t       error = VG_LITE_SUCCESS;

    wait.timeout_ms = 1000;
    wait.event_mask = (uint32_t)~0;
    wait.reset_type = reset_type;

    /* flush cache. */
    vg_lite_hal_barrier();

    vg_lite_hal_poke(VG_LITE_HW_CMDBUF_ADDRESS, physical);
    vg_lite_hal_poke(VG_LITE_HW_CMDBUF_SIZE, (size + 7) / 8);

    error = do_wait(&wait);

    return error;
}
#endif

static uint32_t push_command(uint32_t command, uint32_t data, uint32_t index)
{
    uint32_t address = 0;

    if ((command & 0xFFFF0000) == 0x30010000) {
        address = command & 0x0000FFFF;
        if (address < (sizeof(state_map_table) / sizeof(state_map_table[0]))) {
            state_map_table[address] = index;
        }
    }

    if (NULL == power_context_klogical)
        power_context_klogical = global_power_context.power_context_klogical;

    power_context_klogical[index++] = command;
    power_context_klogical[index++] = data;

    return index;
}

static vg_lite_error_t backup_power_context_buffer(uint32_t* command_buffer_klogical, uint32_t size)
{
    int      index         = 0;
    uint32_t command       = 0;
    uint32_t address       = 0;
    uint32_t context_index = 0;
    uint32_t data          = 0;

    if (NULL == command_buffer_klogical) {
        return VG_LITE_INVALID_ARGUMENT;
    }

    for (index = 0; index < size; index++) {
        command = command_buffer_klogical[index];

        if (((command & 0xFFFF0000) == 0x30010000) && ((index % 2) == 0)) {
            data    = command_buffer_klogical[index + 1];
            address = command & 0x0000FFFF;
            if (address >= (sizeof(state_map_table) / sizeof(state_map_table[0]))) {
                vg_lite_kernel_print("invalid register address, wrong command and data 0x%08X 0x%08X\n", command, data);
                return VG_LITE_INVALID_ARGUMENT;
            }
            context_index = state_map_table[address];
            if (-1 != context_index) {
                if ((uint32_t)(context_index + 1) >= global_power_context.power_context_capacity / 4) {
                    vg_lite_kernel_print("invalid index: context_index=%d\n", context_index);
                    return VG_LITE_INVALID_ARGUMENT;
                }
                power_context_klogical[context_index + 1] = data;
            }
            else {
                if (global_power_context.power_context_size + 8 > global_power_context.power_context_capacity) {
                    vg_lite_kernel_print("power_context overflow: size=%d capacity=%d\n",
                                         global_power_context.power_context_size,
                                         global_power_context.power_context_capacity);
                    return VG_LITE_OUT_OF_RESOURCES;
                }
                power_context_klogical[global_power_context.power_context_size / 4 + 0] = command;
                power_context_klogical[global_power_context.power_context_size / 4 + 1] = data;
                state_map_table[address] = global_power_context.power_context_size / 4;
                global_power_context.power_context_size += 8;
            }
        }
    }

    return VG_LITE_SUCCESS;
}
#endif

static void gpu(int enable)
{
    vg_lite_hw_clock_control_t value;
    uint32_t                   reset_timer       = 2;
    const uint32_t             reset_timer_limit = 1000;
#if gcdVG_ENABLE_AUTO_CLOCK_GATING
    uint32_t data;
#endif

    if (enable) {
        /* Enable clock gating. */
        value.data               = vg_lite_hal_peek(VG_LITE_HW_CLOCK_CONTROL);
        value.control.core_clock_disable = 0;
        vg_lite_hal_poke(VG_LITE_HW_CLOCK_CONTROL, value.data);
        vg_lite_hal_delay(1);

        /* Set clock speed. */
        value.control.scale      = 64;
        value.control.scale_load = 1;
        vg_lite_hal_poke(VG_LITE_HW_CLOCK_CONTROL, value.data);
        vg_lite_hal_delay(1);
        value.control.scale_load = 0;
        vg_lite_hal_poke(VG_LITE_HW_CLOCK_CONTROL, value.data);
        vg_lite_hal_delay(5);

#if gcdVG_ENABLE_DEBUG_REGISTER
        value.control.debug_registers = 0;
        vg_lite_hal_poke(VG_LITE_HW_CLOCK_CONTROL, value.data);
#endif

        /* Perform a soft reset. */
        soft_reset();
        do {
            vg_lite_hal_delay(reset_timer);
            reset_timer *=
                2;  // If reset failed, try again with a longer wait. Need to check why if dead lopp happens here.
        } while (!VG_LITE_KERNEL_IS_GPU_IDLE());

#if gcdVG_ENABLE_AUTO_CLOCK_GATING
        /* Enable Module Clock gating */
        data = vg_lite_hal_peek(VG_LITE_POWER_CONTROL);
        data |= 0x1;
        vg_lite_hal_poke(VG_LITE_POWER_CONTROL, data);
        vg_lite_hal_delay(1);

#if !gcFEATURE_VG_CLOCK_GATING_TS_MODULE
        data = vg_lite_hal_peek(VG_LITE_POWER_MODULE_CONTROL);
        data |= 0x800;
        vg_lite_hal_poke(VG_LITE_POWER_MODULE_CONTROL, data);
        vg_lite_hal_delay(1);
#endif

#if !gcFEATURE_VG_CLOCK_GATING_VG_MODULE
        data = vg_lite_hal_peek(VG_LITE_POWER_MODULE_CONTROL);
        data |= 0x100;
        vg_lite_hal_poke(VG_LITE_POWER_MODULE_CONTROL, data);
        vg_lite_hal_delay(1);
#endif

#endif
    }
    else {
        while (!VG_LITE_KERNEL_IS_GPU_IDLE() &&
            (reset_timer < reset_timer_limit)   // Force shutdown if timeout.
            ) {
            vg_lite_hal_delay(reset_timer);
            reset_timer *= 2;
        }

        /* Set idle speed. */
        value.data               = vg_lite_hal_peek(VG_LITE_HW_CLOCK_CONTROL);
        value.control.scale      = 1;
        value.control.scale_load = 1;
        vg_lite_hal_poke(VG_LITE_HW_CLOCK_CONTROL, value.data);
        vg_lite_hal_delay(1);
        value.control.scale_load = 0;
        vg_lite_hal_poke(VG_LITE_HW_CLOCK_CONTROL, value.data);
        vg_lite_hal_delay(5);

        /* Disable clock gating. */
        value.control.core_clock_disable = 1;
        vg_lite_hal_poke(VG_LITE_HW_CLOCK_CONTROL, value.data);
        vg_lite_hal_delay(1);
    }
}

/* Initialize some customized modeuls [DDRLess]. */
static vg_lite_error_t init_3rd(vg_lite_kernel_initialize_t* data)
{
    vg_lite_error_t error = VG_LITE_SUCCESS;

    /* TODO: Init the YUV<->RGB converters. Reserved for SOC. */
    /* vg_lite_hal_poke(0x00514, data->yuv_pre);
       vg_lite_hal_poke(0x00518, data->yuv_post);
     */
    return error;
}

static vg_lite_error_t init_vglite(vg_lite_kernel_initialize_t* data)
{
    vg_lite_error_t           error = VG_LITE_SUCCESS;
    vg_lite_kernel_context_t* context;
    vg_lite_uint32_t          flags = 0, i;

#if gcdVG_ENABLE_COMMAND_BUFFER_CACHE
    vg_lite_kernel_terminate_t fb_terminate;
#endif

#if gcdVG_ENABLE_BACKUP_COMMAND
    vg_lite_uint32_t index;
#endif

#if defined(__linux__) && !defined(EMULATOR)
    vg_lite_kernel_context_t __user* context_usr;
    vg_lite_kernel_context_t         mycontext = {
        .command_buffer          = { 0 },
        .command_buffer_logical  = { 0 },
        .command_buffer_klogical = { 0 },
        .command_buffer_physical = { 0 },
    };

    // Construct the context.
    context_usr = (vg_lite_kernel_context_t __user*)data->context;
#if LINUX_VERSION_CODE < KERNEL_VERSION(5, 0, 0)
    if (!access_ok(VERIFY_READ, context_usr, sizeof(*context_usr))
        || !access_ok(VERIFY_WRITE, context_usr, sizeof(*context_usr))) {
#else
    if (!access_ok(context_usr, sizeof(*context_usr)) || !access_ok(context_usr, sizeof(*context_usr))) {
#endif
        /* Out of memory. */
        return VG_LITE_OUT_OF_MEMORY;
    }
    context = &mycontext;
#else
    // Construct the context.
    context = data->context;
    if (context == NULL) {
        /* Out of memory. */
        return VG_LITE_OUT_OF_MEMORY;
    }
#endif

    /* Zero out all pointers. */
    for (i = 0; i < CMDBUF_COUNT; i++) {
        context->command_buffer[i]          = NULL;
        context->command_buffer_logical[i]  = NULL;
        context->command_buffer_physical[i] = 0;
    }
    context->tess_buffer      = NULL;
    context->tessbuf_logical  = NULL;
    context->tessbuf_physical = 0;

#if gcdVG_ENABLE_BACKUP_COMMAND
    global_power_context.power_context_logical  = NULL;
    global_power_context.power_context_klogical = NULL;
    global_power_context.power_context_physical = 0;
    global_power_context.power_context          = NULL;
    global_power_context.power_context_capacity = 32 << 10;
    global_power_context.power_context_size     = 0;
#endif

    context->init_command_buffer          = NULL;
    context->init_command_buffer_logical  = NULL;
    context->init_command_buffer_klogical = NULL;
    context->init_command_buffer_physical = 0;
    context->init_command_buffer_size     = 1024;
    context->init_command_buffer_offset   = 0;

#if gcdVG_ENABLE_COMMAND_BUFFER_CACHE
    fb_command_backup.handle                  = NULL;
    fb_command_backup.command_buffer_logical  = NULL;
    fb_command_backup.command_buffer_klogical = NULL;
    fb_command_backup.command_buffer_physical = 0;
    fb_command_backup.command_buffer_size     = CACHE_COMMAND_BUFFER_SIZE;
#endif

    /* Increment reference counter. */
    if (s_reference++ == 0) {
        /* Initialize the SOC. */
        vg_lite_hal_initialize();

        /* Enable the GPU. */
        gpu(1);
    }

    /* Fill in hardware capabilities. */
    data->capabilities.data = 0;

    /* Allocate the command buffer. */
    if (data->command_buffer_size) {
        for (i = 0; i < CMDBUF_COUNT; i++) {
            /* Allocate the memory. */
            error = vg_lite_kernel_vidmem_allocate(&data->command_buffer_size, flags, data->command_buffer_pool,
                                                   &context->command_buffer_logical[i],
                                                   &context->command_buffer_klogical[i],
                                                   &context->command_buffer_physical[i], &context->command_buffer[i]);
            if (error != VG_LITE_SUCCESS) {
                /* Free any allocated memory. */
                vg_lite_kernel_terminate_t terminate = { context };
                do_terminate(&terminate);

                /* Out of memory. */
                ONERROR(error);
            }

            /* Return command buffer logical pointer and GPU address. */
            data->command_buffer[i]     = context->command_buffer_logical[i];
            data->command_buffer_gpu[i] = context->command_buffer_physical[i];
        }
    }

#if gcdVG_ENABLE_BACKUP_COMMAND
    if (global_power_context.power_context_capacity) {
        /*  Allocate the backup buffer. */
        error =
            vg_lite_kernel_vidmem_allocate(&global_power_context.power_context_capacity, flags,
                                           VG_LITE_POOL_RESERVED_MEMORY1, &global_power_context.power_context_logical,
                                           &global_power_context.power_context_klogical,
                                           &global_power_context.power_context_physical,
                                           &global_power_context.power_context);
        if (error != VG_LITE_SUCCESS) {
            /* Free any allocated memory. */
            vg_lite_kernel_terminate_t terminate = { &global_power_context };
            do_terminate(&terminate);

            /* Out of memory. */
            ONERROR(error);
        }

        /* Initialize power context buffer */
        for (i = 0; i < sizeof(state_map_table) / sizeof(state_map_table[0]); i++) state_map_table[i] = -1;
#if (CHIPID == 0x355 || CHIPID == 0x255)
        index = push_command(STATE_COMMAND(0x0A30), 0x00000000, 0);
        index = push_command(STATE_COMMAND(0x0A31), 0x00000000, index);
        index = push_command(STATE_COMMAND(0x0A32), 0x00000000, index);
        index = push_command(STATE_COMMAND(0x0A33), 0x00000000, index);
        index = push_command(STATE_COMMAND(0x0A35), 0x00000000, index);
        index = push_command(STATE_COMMAND(0x0A36), 0x00000000, index);
        index = push_command(STATE_COMMAND(0x0A37), 0x00000000, index);
        index = push_command(STATE_COMMAND(0x0A38), 0x00000000, index);
        index = push_command(STATE_COMMAND(0x0A3A), 0x00000000, index);
        index = push_command(STATE_COMMAND(0x0A3D), 0x00000000, index);
#else
        index = push_command(STATE_COMMAND(0x0A35), 0x00000000, 0);
        index = push_command(STATE_COMMAND(0x0AC8), 0x00000000, index);
        index = push_command(STATE_COMMAND(0x0ACB), 0x00000000, index);
        index = push_command(STATE_COMMAND(0x0ACC), 0x00000000, index);
#endif
        index = push_command(STATE_COMMAND(0x0A90), 0x00000000, index);
        index = push_command(STATE_COMMAND(0x0A91), 0x00000000, index);
        index = push_command(STATE_COMMAND(0x0A92), 0x00000000, index);
        index = push_command(STATE_COMMAND(0x0A93), 0x00000000, index);
        index = push_command(STATE_COMMAND(0x0A94), 0x00000000, index);
        index = push_command(STATE_COMMAND(0x0A95), 0x00000000, index);
        index = push_command(STATE_COMMAND(0x0A96), 0x00000000, index);
        index = push_command(STATE_COMMAND(0x0A97), 0x00000000, index);

        index = push_command(STATE_COMMAND(0x0A10), 0x00000000, index);
        index = push_command(STATE_COMMAND(0x0AC8), 0x00000000, index);
        index = push_command(STATE_COMMAND(0x0AC8), 0x00000000, index);
        index = push_command(STATE_COMMAND(0x0A5C), 0x00000000, index);
        index = push_command(STATE_COMMAND(0x0A5D), 0x00000000, index);
        index = push_command(STATE_COMMAND(0x0A11), 0x00000000, index);
        index = push_command(STATE_COMMAND(0x0A12), 0x00000000, index);
        index = push_command(STATE_COMMAND(0x0A13), 0x00000000, index);

        global_power_context.power_context_size = index * 4;
    }
#endif

#if gcdVG_ENABLE_COMMAND_BUFFER_CACHE
    if (fb_command_backup.command_buffer_size) {
        error = vg_lite_kernel_vidmem_allocate(&fb_command_backup.command_buffer_size, flags,
                                               VG_LITE_POOL_RESERVED_MEMORY1, &fb_command_backup.command_buffer_logical,
                                               &fb_command_backup.command_buffer_klogical,
                                               &fb_command_backup.command_buffer_physical, &fb_command_backup.handle);
        if (error != VG_LITE_SUCCESS) {
            vg_lite_kernel_context_t fb_context;
            fb_context.command_buffer[0]          = fb_command_backup.handle;
            fb_context.command_buffer_logical[0]  = fb_command_backup.command_buffer_logical;
            fb_context.command_buffer_klogical[0] = fb_command_backup.command_buffer_klogical;
            fb_context.command_buffer_physical[0] = fb_command_backup.command_buffer_physical;

            /* Free any allocated memory. */
            fb_terminate.context = &fb_context;
            do_terminate(&fb_terminate);
            ONERROR(error);
        }

        data->fb_command_buffer      = fb_command_backup.command_buffer_logical;
        data->fb_command_buffer_gpu  = fb_command_backup.command_buffer_physical;
        data->fb_command_buffer_size = fb_command_backup.command_buffer_size;
    }
#endif
    /* Allocate init command buffer. 1KB */
    error = vg_lite_kernel_vidmem_allocate(&context->init_command_buffer_size, flags, VG_LITE_POOL_RESERVED_MEMORY1,
                                           &context->init_command_buffer_logical, &context->init_command_buffer_klogical,
                                           &context->init_command_buffer_physical, &context->init_command_buffer);
    if (error != VG_LITE_SUCCESS) {
        /* Free any allocated memory. */
        vg_lite_kernel_terminate_t terminate = { context };
        do_terminate(&terminate);

        /* Out of memory. */
        ONERROR(error);
    }

    /* Allocate the tessellation buffer. */
    if ((data->tess_width > 0) && (data->tess_height > 0)) {
        int width               = data->tess_width;
        int height              = 0;
        int vg_countbuffer_size = 0, total_size = 0, ts_buffer_size = 0;

#if (CHIPID == 0x355 || CHIPID == 0x255)
        {
            unsigned long stride, buffer_size, l1_size, l2_size;
            height = VG_LITE_ALIGN(data->tess_height, 16);
#if (CHIPID == 0x355)
            data->capabilities.cap.l2_cache = 1;
            width                           = VG_LITE_ALIGN(width, 128);
#endif
            /* Check if we can used tiled tessellation (128x16). */
            if (((width & 127) == 0) && ((height & 15) == 0)) {
                data->capabilities.cap.tiled = 0x3;
            }
            else {
                data->capabilities.cap.tiled = 0x2;
            }

            /* Compute tessellation buffer size. */
            stride      = VG_LITE_ALIGN(width * 8, 64);
            buffer_size = VG_LITE_ALIGN(stride * height, 64);
            /* Each bit in the L1 cache represents 64 bytes of tessellation data. */
            l1_size = VG_LITE_ALIGN(VG_LITE_ALIGN(buffer_size / 64, 64) / 8, 64);
#if (CHIPID == 0x355)
            /* Each bit in the L2 cache represents 32 bytes of L1 data. */
            l2_size = VG_LITE_ALIGN(VG_LITE_ALIGN(l1_size / 32, 64) / 8, 64);
#else
            l2_size = 0;
#endif
            total_size     = buffer_size + l1_size + l2_size;
            ts_buffer_size = buffer_size;
        }
#else /* (CHIPID==0x355 || CHIPID==0x255) */
        {
            height = VG_LITE_ALIGN(data->tess_height, 8);
            /* Check if we can used tiled tessellation (128x16). */
            if (((width & 127) == 0) && ((height & 15) == 0)) {
                data->capabilities.cap.tiled = 0x3;
            }
            else {
                data->capabilities.cap.tiled = 0x2;
            }

            vg_countbuffer_size = (height + 13) / 14;
            vg_countbuffer_size = vg_countbuffer_size * 64;
#if gcFEATURE_VG_XNODE_NUMBER
            total_size = 2 * (32 + 9 * (height / 8 + 1)) * 64 + vg_countbuffer_size;
#else
            total_size = 2 * (32 + 5 * (height / 8 + 1)) * 64 + vg_countbuffer_size;
#endif
            if (total_size < MIN_TS_SIZE)
                total_size = MIN_TS_SIZE;
            ts_buffer_size = total_size - vg_countbuffer_size;
        }
#endif /* (CHIPID==0x355 || CHIPID==0x255) */

        /* Allocate the memory. */
        error = vg_lite_kernel_vidmem_allocate((uint32_t*)&total_size, flags, data->tess_buffer_pool,
                                               &context->tessbuf_logical, &context->tessbuf_klogical,
                                               &context->tessbuf_physical, &context->tess_buffer);
        if (error != VG_LITE_SUCCESS) {
            /* Free any allocated memory. */
            vg_lite_kernel_terminate_t terminate = { context };
            do_terminate(&terminate);

            /* Out of memory. */
            ONERROR(error);
        }

        /* Return the tessellation buffer pointers and GPU addresses. */
        data->physical_addr = context->tessbuf_physical;
        data->logical_addr  = (uint8_t*)context->tessbuf_logical;
        data->tessbuf_size  = ts_buffer_size;
        data->countbuf_size = vg_countbuffer_size;
        data->tess_w_h      = width | (height << 16);
    }

#if gcdVG_ENABLE_GPU_RESET
    gpu_reset_count = 0;
#endif
    vg_lite_set_gpu_execute_state(VG_LITE_GPU_STOP);
    /* Enable all interrupts. */
    vg_lite_hal_poke(VG_LITE_INTR_ENABLE, 0xFFFFFFFF);

#if defined(__linux__) && !defined(EMULATOR)
    if (copy_to_user(context_usr, context, sizeof(vg_lite_kernel_context_t)) != 0) {
        // Free any allocated memory.
        vg_lite_kernel_terminate_t terminate = { context };
        do_terminate(&terminate);

        return VG_LITE_NO_CONTEXT;
    }
#endif

on_error:
    return error;
}

static vg_lite_error_t do_initialize(vg_lite_kernel_initialize_t* data)
{
    vg_lite_error_t error = VG_LITE_SUCCESS;
    /* Free any allocated memory for the context. */
    error = init_vglite(data);
    if (error == VG_LITE_SUCCESS)
        error = init_3rd(data);

    return error;
}

static vg_lite_error_t terminate_vglite(vg_lite_kernel_terminate_t* data)
{
    vg_lite_kernel_context_t* context = NULL;
#if defined(__linux__) && !defined(EMULATOR)
    vg_lite_kernel_context_t mycontext = {
        .command_buffer          = { 0 },
        .command_buffer_logical  = { 0 },
        .command_buffer_klogical = { 0 },
        .command_buffer_physical = { 0 },
    };
    if (copy_from_user(&mycontext, data->context, sizeof(vg_lite_kernel_context_t)) != 0) {
        return VG_LITE_NO_CONTEXT;
    }
    context = &mycontext;
#else
    context = data->context;
#endif

    /* Free any allocated memory for the context. */
    if (context->command_buffer[0]) {
        /* Free the command buffer. */
        vg_lite_kernel_vidmem_free(context->command_buffer[0]);
        context->command_buffer[0] = NULL;
    }

#if !gcFEATURE_VG_SINGLE_COMMAND_BUFFER
    if (context->command_buffer[1]) {
        /* Free the command buffer. */
        vg_lite_kernel_vidmem_free(context->command_buffer[1]);
        context->command_buffer[1] = NULL;
    }
#endif

    if (context->init_command_buffer) {
        /* Free the init command buffer. */
        vg_lite_kernel_vidmem_free(context->init_command_buffer);
        context->init_command_buffer = NULL;
    }

#if gcdVG_ENABLE_BACKUP_COMMAND
    if (global_power_context.power_context) {
        /* Free the power context. */
        vg_lite_kernel_vidmem_free(global_power_context.power_context);
        global_power_context.power_context = NULL;
    }
#endif

#if gcdVG_ENABLE_COMMAND_BUFFER_CACHE
    if (fb_command_backup.handle) {
        /* Free the backup command buffer. */
        vg_lite_kernel_vidmem_free(fb_command_backup.handle);
        fb_command_backup.handle = NULL;
    }
#endif

    if (context->tess_buffer) {
        /* Free the tessellation buffer. */
        vg_lite_kernel_vidmem_free(context->tess_buffer);
        context->tess_buffer = NULL;
    }
    vg_lite_hal_free_os_heap();
    /* Decrement reference counter. */
    if (--s_reference == 0) {
        /* Disable the GPU. */
        gpu(0);

        /* De-initialize the SOC. */
        vg_lite_hal_deinitialize();
    }

#if defined(__linux__) && !defined(EMULATOR)
    if (copy_to_user((vg_lite_kernel_context_t __user*)data->context, &mycontext, sizeof(vg_lite_kernel_context_t))
        != 0) {
        return VG_LITE_NO_CONTEXT;
    }
#endif
    return VG_LITE_SUCCESS;
}

static vg_lite_error_t terminate_3rd(vg_lite_kernel_terminate_t* data)
{
    /* TODO: Terminate the converters. */

    return VG_LITE_SUCCESS;
}

static vg_lite_error_t do_terminate(vg_lite_kernel_terminate_t* data)
{
    terminate_vglite(data);
    terminate_3rd(data);

    return VG_LITE_SUCCESS;
}

static vg_lite_error_t vg_lite_kernel_vidmem_allocate(uint32_t* bytes, uint32_t flags, vg_lite_vidmem_pool_t pool,
                                                      void** memory, void** kmemory, uint32_t* memory_gpu,
                                                      void** memory_handle)
{
    vg_lite_error_t error = VG_LITE_SUCCESS;

    error = vg_lite_hal_allocate_contiguous(*bytes, pool, memory, kmemory, memory_gpu, memory_handle);
    if (VG_IS_ERROR(error)) {
        ONERROR(error);
    }

    return error;
on_error:
    return error;
}

static vg_lite_error_t vg_lite_kernel_vidmem_free(void* handle)
{
    vg_lite_error_t error = VG_LITE_SUCCESS;

    vg_lite_hal_free_contiguous(handle);

    return error;
}

static vg_lite_error_t do_allocate(vg_lite_kernel_allocate_t* data)
{
    vg_lite_error_t error = VG_LITE_SUCCESS;

    error = vg_lite_kernel_vidmem_allocate(&data->bytes, data->flags, data->pool, &data->memory, &data->kmemory,
                                           &data->memory_gpu, &data->memory_handle);

    return error;
}

static vg_lite_error_t do_free(vg_lite_kernel_free_t* data)
{
    vg_lite_error_t error = VG_LITE_SUCCESS;

    error = vg_lite_kernel_vidmem_free(data->memory_handle);

    return error;
}

static vg_lite_error_t do_submit(vg_lite_kernel_submit_t* data)
{
    uint32_t                  offset, physical;
    vg_lite_kernel_context_t* context = NULL;

#if defined(__linux__) && !defined(EMULATOR)
    vg_lite_kernel_context_t mycontext = {
        .command_buffer          = { 0 },
        .command_buffer_logical  = { 0 },
        .command_buffer_klogical = { 0 },
        .command_buffer_physical = { 0 },
    };
    if (data->command_id >= CMDBUF_COUNT) {
        vg_lite_kernel_print("command_id out of bounds: %d >= %d\n", data->command_id, CMDBUF_COUNT);
        return VG_LITE_INVALID_ARGUMENT;
    }
    if (copy_from_user(&mycontext, data->context, sizeof(vg_lite_kernel_context_t)) != 0) {
        return VG_LITE_NO_CONTEXT;
    }
    context  = &mycontext;
    physical = context->command_buffer_physical[data->command_id];
#else
    if (data->command_id >= CMDBUF_COUNT) {
        vg_lite_kernel_print("command_id out of bounds: %d >= %d\n", data->command_id, CMDBUF_COUNT);
        return VG_LITE_INVALID_ARGUMENT;
    }
    if (data->context == NULL) {
        return VG_LITE_NO_CONTEXT;
    }

    context  = data->context;
    physical = data->context->command_buffer_physical[data->command_id];
#endif
    /* Perform a memory barrier. */
    vg_lite_hal_barrier();

    offset = (uint8_t*)data->commands - (uint8_t*)context->command_buffer_logical[data->command_id];

#if gcdVG_ENABLE_BACKUP_COMMAND
    backup_power_context_buffer((uint32_t*)((uint8_t*)context->command_buffer_klogical[data->command_id] + offset),
                                (data->command_size + 3) / 4);
    backup_command_buffer_physical = physical + offset;
    backup_command_buffer_klogical = (uint32_t*)((uint8_t*)context->command_buffer_klogical[data->command_id] + offset);
    backup_command_buffer_size     = data->command_size;
#endif

#if gcdVG_RECORD_HARDWARE_RUNNING_TIME
#ifdef __linux__
    if (!timming_flag) {
        start_time   = jiffies;
        timming_flag = 1;
    }

#elif defined(FREERTOS)
#if defined(VSI_M33_FREERTOS)
    if (!timming_flag) {
        start_time   = get_run_time_counter_us();
        timming_flag = 1;
    }
#else
    if (!timming_flag) {
        start_time   = xTaskGetTickCount();
        timming_flag = 1;
    }
#endif

#else
    if (!timming_flag) {
        gettimeofday(&start_time, NULL);
        timming_flag = 1;
    }
#endif
#endif

    /* set gpu to busy state  */
    vg_lite_set_gpu_execute_state(VG_LITE_GPU_RUN);

    /* Write the registers to kick off the command execution (CMDBUF_SIZE). */
    vg_lite_hal_poke(VG_LITE_HW_CMDBUF_ADDRESS, physical + offset);
    vg_lite_hal_poke(VG_LITE_HW_CMDBUF_SIZE, (data->command_size + 7) / 8);

    return VG_LITE_SUCCESS;
}

#if gcdVG_ENABLE_DUMP_COMMAND && gcdVG_ENABLE_BACKUP_COMMAND
static void dump_last_frame(vg_lite_kernel_context_t* context)
{
    uint32_t* ptr;
    uint32_t  size;
    uint32_t  i    = 0;
    uint32_t  data = 0;

    ptr  = (uint32_t*)context->init_command_buffer_klogical;
    size = context->init_command_buffer_offset / 4;

    vg_lite_kernel_print("This is init command buffer:\n");
    vg_lite_kernel_print("@[%s 0x%08X 0x%08X\n", "command", context->init_command_buffer_physical, size * 4);
    int temp_value = size % 4;
    for (i = 0; i < size - temp_value; i += 4) {
        vg_lite_kernel_print("  0x%08X 0x%08X 0x%08X 0x%08X\n", ptr[i], ptr[i + 1], ptr[i + 2], ptr[i + 3]);
    }
    if (temp_value) {
        int j = size % 4;
        switch (j) {
        case 1:
            vg_lite_kernel_print("  0x%08X\n", ptr[size - 1]);
            break;
        case 2:
            vg_lite_kernel_print("  0x%08X 0x%08X\n", ptr[size - 2], ptr[size - 1]);
            break;
        case 3:
            vg_lite_kernel_print("  0x%08X 0x%08X 0x%08X\n", ptr[size - 3], ptr[size - 2], ptr[size - 1]);
            break;
        default:
            break;
        }
    }
    vg_lite_kernel_print("] -- %s\n", "command");

    ptr  = backup_command_buffer_klogical;
    size = backup_command_buffer_size / 4;

    vg_lite_kernel_print("the last submit command before hang:\n");
    vg_lite_kernel_print("@[%s 0x%08X 0x%08X\n", "command", backup_command_buffer_klogical, size * 4);
    temp_value = size % 4;
    for (i = 0; i < size - temp_value; i += 4) {
        vg_lite_kernel_print("  0x%08X 0x%08X 0x%08X 0x%08X\n", ptr[i], ptr[i + 1], ptr[i + 2], ptr[i + 3]);
    }
    if (temp_value) {
        int j = size % 4;
        switch (j) {
        case 1:
            vg_lite_kernel_print("  0x%08X\n", ptr[size - 1]);
            break;
        case 2:
            vg_lite_kernel_print("  0x%08X 0x%08X\n", ptr[size - 2], ptr[size - 1]);
            break;
        case 3:
            vg_lite_kernel_print("  0x%08X 0x%08X 0x%08X\n", ptr[size - 3], ptr[size - 2], ptr[size - 1]);
            break;
        default:
            break;
        }
    }

    vg_lite_kernel_print("] -- %s\n", "command");

    data = vg_lite_hal_peek(VG_LITE_HW_IDLE);
    vg_lite_kernel_print("vgidle reg = 0x%08X\n", data);
}
#endif

static vg_lite_error_t do_wait(vg_lite_kernel_wait_t* data)
{
    vg_lite_kernel_context_t* context = NULL;
#if defined(__linux__) && !defined(EMULATOR)
    vg_lite_kernel_context_t mycontext = {
        .command_buffer          = { 0 },
        .command_buffer_logical  = { 0 },
        .command_buffer_klogical = { 0 },
        .command_buffer_physical = { 0 },
    };

    if (copy_from_user(&mycontext, data->context, sizeof(vg_lite_kernel_context_t)) != 0) {
        return VG_LITE_NO_CONTEXT;
    }
    context = &mycontext;
#else
    context = data->context;
    if (context == NULL) {
        return VG_LITE_NO_CONTEXT;
    }
#endif
#if gcdVG_ENABLE_GPU_RESET && gcdVG_ENABLE_BACKUP_COMMAND
    vg_lite_error_t error = VG_LITE_SUCCESS;
#endif

    /* Wait for interrupt. */
#if gcdVG_DUMP_DEBUG_REGISTER
    if (!vg_lite_hal_wait_interrupt(5000, data->event_mask, &data->event_got)) {
        /* Timeout. */
        unsigned int debug;
        unsigned int iter;

        debug = vg_lite_hal_peek(VG_LITE_HW_IDLE);
        vg_lite_kernel_print("idle = 0x%x\n", debug);

        debug = vg_lite_hal_peek(VG_LITE_HW_CLOCK_CONTROL);
        vg_lite_kernel_print("QAHiClockControl = 0x%x\n", debug);

        for (iter = 0; iter < 16; iter++) {
            vg_lite_hal_poke(0x470, iter);
            debug = vg_lite_hal_peek(0x448);
            vg_lite_kernel_print("0x448[%d] = 0x%x\n", iter, debug);
        }
        for (iter = 0; iter < 16; iter++) {
            vg_lite_hal_poke(0x470, iter << 8);
            debug = vg_lite_hal_peek(0x44C);
            vg_lite_kernel_print("0x44c[%d] = 0x%x\n", iter, debug);
        }
        for (iter = 0; iter < 28; iter++) {
            vg_lite_hal_poke(0x470, iter << 16);
            debug = vg_lite_hal_peek(0x450);
            vg_lite_kernel_print("0x450[%d] = 0x%x\n", iter, debug);
        }
        for (iter = 0; iter < 31; iter++) {
            vg_lite_hal_poke(0x470, iter << 24);
            debug = vg_lite_hal_peek(0x454);
            vg_lite_kernel_print("0x454[%d] = 0x%x\n", iter, debug);
        }
        for (iter = 128; iter < 133; iter++) {
            vg_lite_hal_poke(0x470, iter << 24);
            debug = vg_lite_hal_peek(0x454);
            vg_lite_kernel_print("0x454[%d] = 0x%x\n", iter, debug);
        }
        for (iter = 0; iter < 21; iter++) {
            vg_lite_hal_poke(0x474, iter);
            debug = vg_lite_hal_peek(0x458);
            vg_lite_kernel_print("0x458[%d] = 0x%x\n", iter, debug);
        }
        for (iter = 0; iter < 62; iter++) {
            vg_lite_hal_poke(0x474, iter << 8);
            debug = vg_lite_hal_peek(0x45C);
            vg_lite_kernel_print("0x45C[%d] = 0x%x\n", iter, debug);
        }
        for (iter = 0; iter < 16; iter++) {
            vg_lite_hal_poke(0x474, iter << 16);
            debug = vg_lite_hal_peek(0x460);
            vg_lite_kernel_print("0x460[%d] = 0x%x\n", iter, debug);
        }
        for (iter = 0x40; iter <= 0x60; iter += 4) {
            debug = vg_lite_hal_peek(iter);
            vg_lite_kernel_print("0x%x = 0x%x\n", iter, debug);
        }

        debug = vg_lite_hal_peek(0x438);
        vg_lite_kernel_print("0x%x = 0x%x\n", 0x438, debug);
        debug = vg_lite_hal_peek(0x43C);
        vg_lite_kernel_print("0x%x = 0x%x\n", 0x43C, debug);
        debug = vg_lite_hal_peek(0x440);
        vg_lite_kernel_print("0x%x = 0x%x\n", 0x440, debug);
        debug = vg_lite_hal_peek(0x444);
        vg_lite_kernel_print("0x%x = 0x%x\n", 0x444, debug);
        debug = vg_lite_hal_peek(0x500);
        vg_lite_kernel_print("0x%x = 0x%x\n", 0x500, debug);
        debug = vg_lite_hal_peek(0x504);
        vg_lite_kernel_print("0x%x = 0x%x\n", 0x504, debug);
        debug = vg_lite_hal_peek(0x508);
        vg_lite_kernel_print("0x%x = 0x%x\n", 0x508, debug);
        debug = vg_lite_hal_peek(0x10);
        vg_lite_kernel_print("0x%x = 0x%x\n", 0x10, debug);

        for (iter = 0x14; iter <= 0x34; iter += 4) {
            debug = vg_lite_hal_peek(iter);
            vg_lite_kernel_print("0x%x = 0x%08x\n", iter, debug);
        }

        debug = vg_lite_hal_peek(0x98);
        vg_lite_kernel_print("0x%x = 0x%08x\n", 0x98, debug);
        debug = vg_lite_hal_peek(0xA4);
        vg_lite_kernel_print("0x%x = 0x%08x\n", 0xA4, debug);
        debug = vg_lite_hal_peek(0xA8);
        vg_lite_kernel_print("0x%x = 0x%08x\n", 0xA8, debug);
        debug = vg_lite_hal_peek(0xE8);
        vg_lite_kernel_print("0x%x = 0x%08x\n", 0xE8, debug);
#if gcdVG_ENABLE_DUMP_COMMAND && gcdVG_ENABLE_BACKUP_COMMAND
        dump_last_frame(context);
#endif
        return VG_LITE_TIMEOUT;
    }
#else
    if (!vg_lite_hal_wait_interrupt(data->timeout_ms, data->event_mask, &data->event_got)) {
        /* Timeout. */
        unsigned int debug;
        debug = vg_lite_hal_peek(VG_LITE_HW_IDLE);
        if (!VG_LITE_KERNEL_IS_GPU_IDLE()) {
            vg_lite_kernel_print("GPU hang.\n");
            vg_lite_kernel_print("GPU idle register = 0x%x\n", debug);
        }

#if gcdVG_ENABLE_DUMP_COMMAND && gcdVG_ENABLE_BACKUP_COMMAND
        dump_last_frame(context);
#endif

#if gcdVG_ENABLE_GPU_RESET && gcdVG_ENABLE_BACKUP_COMMAND
        gpu_reset_count++;
        if (gpu_reset_count <= 1) {
            if (data->reset_type == RESTORE_INIT_COMMAND) {
                error = VG_LITE_SUCCESS;
            }
            else if (data->reset_type == RESTORE_LAST_COMMAND) {
                error = VG_LITE_SUCCESS;
            }
            else if (data->reset_type == RESTORE_ALL_COMMAND) {
                /* reset and enable the GPU interrupt */
                gpu(1);
                vg_lite_hal_poke(VG_LITE_INTR_ENABLE, 0xFFFFFFFF);
                /* restore gpu state */
                error = execute_command(global_power_context.power_context_physical,
                                        global_power_context.power_context_size + 32, RESTORE_INIT_COMMAND);
                error =
                    execute_command(backup_command_buffer_physical, backup_command_buffer_size, RESTORE_LAST_COMMAND);
            }
            else {
                error = VG_LITE_TIMEOUT;
            }
            gpu_reset_count = 0;
            return error;
        }
        vg_lite_kernel_print("GPU reset fail!\n");
#endif
        return VG_LITE_TIMEOUT;
    }
#endif

#if gcFEATURE_VG_FLEXA
    if (data->event_got & FLEXA_TIMEOUT)
        return VG_LITE_FLEXA_TIME_OUT;
    if (data->event_got & FLEXA_OUT_OF_SYNC)
        return VG_LITE_FLEXA_OUTOFSYNC;

#endif
    /* set gpu to idle state  */
    vg_lite_set_gpu_execute_state(VG_LITE_GPU_STOP);

    return VG_LITE_SUCCESS;
}

#if gcdVG_ENABLE_BACKUP_COMMAND
static vg_lite_error_t restore_gpu_state(void)
{
    vg_lite_error_t error      = VG_LITE_SUCCESS;
    int             i          = 0;
    uint32_t        total_size = 0;

    power_context_klogical[global_power_context.power_context_size / 4 + 0] = 0x30010A1B;
    power_context_klogical[global_power_context.power_context_size / 4 + 1] = 0x00000001;
    power_context_klogical[global_power_context.power_context_size / 4 + 2] = 0x10000007;
    power_context_klogical[global_power_context.power_context_size / 4 + 3] = 0x00000000;
    power_context_klogical[global_power_context.power_context_size / 4 + 4] = 0x20000007;
    power_context_klogical[global_power_context.power_context_size / 4 + 5] = 0x00000000;
    power_context_klogical[global_power_context.power_context_size / 4 + 6] = 0x00000000;
    power_context_klogical[global_power_context.power_context_size / 4 + 7] = 0x00000000;
    total_size = global_power_context.power_context_size + 32;

    vg_lite_kernel_print("after resume and the power_context is:\n");
    for (i = 0; i < total_size / 4; i += 4) {
        vg_lite_kernel_print("0x%08X 0x%08X", power_context_klogical[i], power_context_klogical[i + 1]);
        if ((i + 2) <= (total_size / 4 - 1))
#if defined(__linux__)
            vg_lite_kernel_print(KERN_CONT " 0x%08X 0x%08X\n", power_context_klogical[i + 2],
                                 power_context_klogical[i + 3]);
#else
            vg_lite_kernel_print(" 0x%08X 0x%08X\n", power_context_klogical[i + 2], power_context_klogical[i + 3]);
#endif
    }
    vg_lite_kernel_print("global_power_context size = %d\n", total_size);

    /* submit the backup power context */
    error = restore_init_command(global_power_context.power_context_physical, total_size);
    if (error == VG_LITE_SUCCESS)
        vg_lite_kernel_print("Initialize the GPU state success!\n");

    /* submit last frame before suspend */
    /*error = restore_init_command(backup_command_buffer_physical, backup_command_buffer_size);
    if (error == VG_LITE_SUCCESS)
        vg_lite_kernel_print("Initialize the GPU state success!\n");*/

    return error;
}
#endif

static vg_lite_error_t do_reset(vg_lite_kernel_reset_t* data)
{
#if gcdVG_ENABLE_DELAY_RESUME
    if (data->delay_resume_flag == 1) {
        /* If delay resume is enabled, power and clock should be turned on first.*/
        vg_lite_hal_initialize();
    }
#endif
    /* reset and enable the GPU interrupt */
    gpu(1);

#if gcdVG_ENABLE_BACKUP_COMMAND
    restore_gpu_state();
#endif

    vg_lite_hal_poke(VG_LITE_INTR_ENABLE, 0xFFFFFFFF);

    return VG_LITE_SUCCESS;
}

static vg_lite_error_t do_gpu_close(void)
{
    gpu(0);

    vg_lite_kernel_hintmsg("gpu is shutdown!\n");

    return VG_LITE_SUCCESS;
}

static vg_lite_error_t do_debug(void)
{
    return VG_LITE_SUCCESS;
}

static vg_lite_error_t do_map(vg_lite_kernel_map_t* data)
{
    data->memory_handle =
        vg_lite_hal_map(data->flags, data->bytes, data->logical, data->physical, data->dma_buf_fd, &data->memory_gpu);
    if (data->memory_handle == NULL)
        return VG_LITE_OUT_OF_RESOURCES;
    else if ((long)data->memory_handle == (long)-1)
        return VG_LITE_NOT_SUPPORT;
    else
        return VG_LITE_SUCCESS;
}

static vg_lite_error_t do_unmap(vg_lite_kernel_unmap_t* data)
{
    vg_lite_hal_unmap(data->memory_handle);

    return VG_LITE_SUCCESS;
}

static vg_lite_error_t do_peek(vg_lite_kernel_info_t* data)
{
    data->reg = vg_lite_hal_peek(data->addr);

    return VG_LITE_SUCCESS;
}

#if gcFEATURE_VG_MESH_FOR_FRAME
static vg_lite_error_t do_target_mesh_set_control(vg_lite_kernel_mesh_info_t* data)
{
    vg_lite_hal_poke(0x0520, data->mesh_control);

    return VG_LITE_SUCCESS;
}

static vg_lite_error_t do_target_mesh_set_w_h(vg_lite_kernel_mesh_info_t* data)
{
    vg_lite_hal_poke(0x0530, data->width | (data->height << 16));

    return VG_LITE_SUCCESS;
}
#endif

#if gcFEATURE_VG_FLEXA
static vg_lite_error_t do_flexa_enable(vg_lite_kernel_flexa_info_t* data)
{
    vg_lite_hal_poke(0x0520, data->sync_mode | data->mesh_size);
#if gcdVG_ENABLE_DUMP_AHB_REGISTER
    vg_lite_kernel_print("\n  0x520: sync_mode: %d, mesh_size: %d \n", data->sync_mode, data->mesh_size);
    vg_lite_kernel_print("\n  VG AHB register 0x520: 0x%x\n", data->sync_mode | data->mesh_size);
#endif

    return VG_LITE_SUCCESS;
}

static vg_lite_error_t do_flexa_set_target_w_h(vg_lite_kernel_flexa_info_t* data)
{
    vg_lite_hal_poke(0x0530, data->target_width | (data->target_height << 16));
#if gcdVG_ENABLE_DUMP_AHB_REGISTER
    vg_lite_kernel_print("\n  VG AHB register 0x530: 0x%x\n", data->target_width | (data->target_height << 16));
#endif
    return VG_LITE_SUCCESS;
}

static vg_lite_error_t do_flexa_set_consumer0_address(vg_lite_kernel_flexa_info_t* data)
{
    vg_lite_hal_poke(0x03608, data->segment_address);

    vg_lite_hal_poke(0x0360C, data->segment_count);

    vg_lite_hal_poke(0x03614, data->segment_offset);

    vg_lite_hal_poke(0x03610, data->segment_size);

    vg_lite_hal_poke(0x03618, data->plane2_stream_id | data->sbi_mode | data->start_flag | data->reset_flag
                                  | data->consumer0_start_timeout_mode | data->consumer0_request_timeout_mode
                                  | data->consumer0_consumer_id);

    return VG_LITE_SUCCESS;
}

static vg_lite_error_t do_flexa_set_consumer1_address(vg_lite_kernel_flexa_info_t* data)
{
    vg_lite_hal_poke(0x03624, data->segment_address);

    vg_lite_hal_poke(0x03628, data->segment_count);

    vg_lite_hal_poke(0x03630, data->segment_offset);

    vg_lite_hal_poke(0x0362C, data->segment_size);

    vg_lite_hal_poke(0x03634, data->plane1_stream_id | data->sbi_mode | data->start_flag | data->reset_flag
                                  | data->consumer1_start_timeout_mode | data->consumer1_request_timeout_mode
                                  | data->consumer1_consumer_id);

#if gcdVG_ENABLE_DUMP_AHB_REGISTER
    vg_lite_kernel_print("VG_FLEXA register 0x03624, segment_address: 0x%x \n", data->segment_address);
    vg_lite_kernel_print("\n  VG AHB register 0x03624: 0x%x \n", data->segment_address);

    vg_lite_kernel_print("VG_FLEXA register 0x03628, segment_count: %d \n", data->segment_count);
    vg_lite_kernel_print("\n  VG AHB register 0x03628: 0x%x\n", data->segment_count);

    vg_lite_kernel_print("VG_FLEXA register 0x03630, segment_offset: %d\n", data->segment_offset);
    vg_lite_kernel_print("\n  VG AHB register 0x03630: 0x%x\n", data->segment_offset);

    vg_lite_kernel_print("VG_FLEXA register 0x0362c, segment_size: %d\n", data->segment_size);
    vg_lite_kernel_print("\n  VG AHB register 0x0362C: 0x%x\n", data->segment_size);

    vg_lite_kernel_print(
        "VG_FLEXA register 0x03634, stream_id: %d, sbi_mode: %d, start_flag: %d, stop_flag: %d, reset_flag: %d\n",
        data->plane1_stream_id, data->sbi_mode, data->start_flag, data->stop_flag, data->reset_flag);
    vg_lite_kernel_print(
        "VG_FLEXA register 0x03634, consumer_start_timeout_mode: %d, consumer_request_timeout_mode: %d, "
        "consumer_consumer_id: %d\n",
        data->consumer1_start_timeout_mode, data->consumer1_request_timeout_mode, data->consumer1_consumer_id);
    vg_lite_kernel_print("\n  VG AHB register 0x03634: 0x%x\n",
                         data->plane1_stream_id | data->sbi_mode | data->start_flag | data->reset_flag
                             | data->consumer1_start_timeout_mode | data->consumer1_request_timeout_mode
                             | data->consumer1_consumer_id);

#endif

    return VG_LITE_SUCCESS;
}

static vg_lite_error_t do_flexa_set_distribute_consumer1(vg_lite_kernel_flexa_info_t* data)
{
    vg_lite_hal_poke(0x03604, data->consumer1_set | data->consumer0_set);

    vg_lite_hal_poke(0x03624, data->segment_address);

    vg_lite_hal_poke(0x03628, data->segment_count);

    vg_lite_hal_poke(0x03630, data->segment_offset);

    vg_lite_hal_poke(0x0362C, data->segment_size);

    vg_lite_hal_poke(0x03634, data->plane1_stream_id | data->sbi_mode | data->start_flag | data->reset_flag
                                  | data->consumer1_start_timeout_mode | data->consumer1_request_timeout_mode
                                  | data->consumer1_consumer_id);

#if gcdVG_ENABLE_DUMP_AHB_REGISTER
    vg_lite_kernel_print("VG_FLEXA register 0x03604, consumer1_set: %d, consumer0_set: %d\n", data->consumer1_set,
                         data->consumer0_set);
    vg_lite_kernel_print("\n  VG AHB register 0x03604: 0x%x\n", data->consumer1_set | data->consumer0_set);

    vg_lite_kernel_print("VG_FLEXA register 0x03624, consumer1_segment_address: 0x%x\n", data->segment_address);
    vg_lite_kernel_print("\n  VG AHB register 0x03624: 0x%x\n", data->segment_address);

    vg_lite_kernel_print("VG_FLEXA register 0x03628, consumer1_segment_count: %d\n", data->segment_count);
    vg_lite_kernel_print("\n  VG AHB register 0x03628: 0x%x\n", data->segment_count);

    vg_lite_kernel_print("VG_FLEXA register 0x03630, consumer1_segment_offset: %d\n", data->segment_offset);
    vg_lite_kernel_print("\n  VG AHB register 0x03630: 0x%x\n", data->segment_offset);

    vg_lite_kernel_print("VG_FLEXA register 0x0362C, consumer1_segment_size: %d\n", data->segment_size);
    vg_lite_kernel_print("\n  VG AHB register 0x0362C: 0x%x\n", data->segment_size);

    vg_lite_kernel_print(
        "VG_FLEXA register 0x03634, stream_id: %d, sbi_mode: %d, start_flag: %d, stop_flag: %d, reset_flag: %d\n",
        data->plane1_stream_id, data->sbi_mode, data->start_flag, data->stop_flag, data->reset_flag);
    vg_lite_kernel_print(
        "VG_FLEXA register 0x03634, consumer_start_timeout_mode: %d, consumer_request_timeout_mode: %d, "
        "consumer_consumer_id: %d\n",
        data->consumer1_start_timeout_mode, data->consumer1_request_timeout_mode, data->consumer1_consumer_id);
    vg_lite_kernel_print("\n  VG AHB register 0x03634: 0x%x\n",
                         data->plane1_stream_id | data->sbi_mode | data->start_flag | data->reset_flag
                             | data->consumer1_start_timeout_mode | data->consumer1_request_timeout_mode
                             | data->consumer1_consumer_id);
#endif
    return VG_LITE_SUCCESS;
}

static vg_lite_error_t do_flexa_set_distribute_consumer0(vg_lite_kernel_flexa_info_t* data)
{
    vg_lite_hal_poke(0x03604, data->consumer1_set | data->consumer0_set);

    vg_lite_hal_poke(0x03608, data->segment_address);

    vg_lite_hal_poke(0x0360C, data->segment_count);

    vg_lite_hal_poke(0x03614, data->segment_offset);

    vg_lite_hal_poke(0x03610, data->segment_size);

    vg_lite_hal_poke(0x03618, data->plane2_stream_id | data->sbi_mode | data->start_flag | data->reset_flag
                                  | data->consumer0_start_timeout_mode | data->consumer0_request_timeout_mode
                                  | data->consumer0_consumer_id);
#if gcdVG_ENABLE_DUMP_AHB_REGISTER
    vg_lite_kernel_print("VG_FLEXA register 0x03604, consumer1_set: %d, consumer0_set: %d\n", data->consumer1_set,
                         data->consumer0_set);
    vg_lite_kernel_print("\n  VG AHB register 0x03604: 0x%x\n", data->consumer1_set | data->consumer0_set);

    vg_lite_kernel_print("VG_FLEXA register 0x03608, consumer0_segment_address: 0x%x\n", data->segment_address);
    vg_lite_kernel_print("\n  VG AHB register 0x03608: 0x%x\n", data->segment_address);

    vg_lite_kernel_print("VG_FLEXA register 0x0360C, consumer0_segment_count: %d\n", data->segment_count);
    vg_lite_kernel_print("\n  VG AHB register 0x0360C: 0x%x\n", data->segment_count);

    vg_lite_kernel_print("VG_FLEXA register 0x03614, consumer0_segment_count: %d\n", data->segment_offset);
    vg_lite_kernel_print("\n  VG AHB register 0x03614: 0x%x\n", data->segment_offset);

    vg_lite_kernel_print("VG_FLEXA register 0x03610, consumer0_segment_size: %d\n", data->segment_size);
    vg_lite_kernel_print("\n  VG AHB register 0x03610: 0x%x\n", data->segment_size);

    vg_lite_kernel_print(
        "VG_FLEXA register 0x03618, stream_id: %d, sbi_mode: %d, start_flag: %d, stop_flag: %d, reset_flag: %d\n",
        data->plane2_stream_id, data->sbi_mode, data->start_flag, data->stop_flag, data->reset_flag);
    vg_lite_kernel_print(
        "VG_FLEXA register 0x03618, consumer_start_timeout_mode: %d, consumer_request_timeout_mode: %d, "
        "consumer_consumer_id: %d\n",
        data->consumer0_start_timeout_mode, data->consumer0_request_timeout_mode, data->consumer0_consumer_id);
    vg_lite_kernel_print("\n  VG AHB register 0x03618: 0x%x\n",
                         data->plane2_stream_id | data->sbi_mode | data->start_flag | data->reset_flag
                             | data->consumer0_start_timeout_mode | data->consumer0_request_timeout_mode
                             | data->consumer0_consumer_id);
#endif
    return VG_LITE_SUCCESS;
}

static vg_lite_error_t do_flexa_set_consumer1_coupled_segment(vg_lite_kernel_flexa_info_t* data)
{
    uint32_t value = 0;

    /* HW doc sequence for coupled segment (must follow exactly):
     * 1. gcregFlexaDistributionControl (0x03604): enable coupled segments FIRST.
     * 2. base regs: BaseAddr/SegmentBufferSet/BufferSize/BufferOffset (0x03624/28/2C/30).
     * 3. coupled segment regs: addr/size/offset (0x03678/7C/80, 0x03688/8C/90;
     *    when seg0+seg1 both enabled, both register sets are configured).
     * 4. Control (0x03634) to start the stream LAST.
     * Step 5 (trigger FE) is done by vg_lite_flexa_enable() outside the kernel. */

    /* Step 1 */
    value = vg_lite_hal_peek(0x03604);
    value &= ~((1u << 4) | (1u << 5));
    if (data->coupled_seg0_enable)
        value |= (1u << 4);
    if (data->coupled_seg1_enable)
        value |= (1u << 5);
    vg_lite_hal_poke(0x03604, value);

    /* Step 2 */
    vg_lite_hal_poke(0x03624, data->segment_address);
    vg_lite_hal_poke(0x03628, data->segment_count);
    vg_lite_hal_poke(0x0362C, data->segment_size);
    vg_lite_hal_poke(0x03630, data->segment_offset);

    /* Step 3 */
    if (data->coupled_seg0_enable) {
        vg_lite_hal_poke(0x03678, data->coupled_seg0_address);
        vg_lite_hal_poke(0x0367C, data->coupled_seg0_size);
        vg_lite_hal_poke(0x03680, data->coupled_seg0_offset);
    }
    if (data->coupled_seg1_enable) {
        vg_lite_hal_poke(0x03688, data->coupled_seg1_address);
        vg_lite_hal_poke(0x0368C, data->coupled_seg1_size);
        vg_lite_hal_poke(0x03690, data->coupled_seg1_offset);
    }

    /* Step 4: control LAST to start the stream */
    vg_lite_hal_poke(0x03634, data->plane1_stream_id | data->sbi_mode | data->start_flag | data->reset_flag
                                  | data->consumer1_start_timeout_mode | data->consumer1_request_timeout_mode
                                  | data->consumer1_consumer_id);

#if gcdVG_ENABLE_DUMP_AHB_REGISTER
    vg_lite_kernel_print("\n  VG AHB register 0x03604: 0x%x\n", value);
    vg_lite_kernel_print("\n  VG AHB register 0x03624: 0x%x\n", data->segment_address);
    vg_lite_kernel_print("\n  VG AHB register 0x03628: 0x%x\n", data->segment_count);
    vg_lite_kernel_print("\n  VG AHB register 0x0362C: 0x%x\n", data->segment_size);
    vg_lite_kernel_print("\n  VG AHB register 0x03630: 0x%x\n", data->segment_offset);
    if (data->coupled_seg0_enable) {
        vg_lite_kernel_print("\n  VG AHB register 0x03678: 0x%x\n", data->coupled_seg0_address);
        vg_lite_kernel_print("\n  VG AHB register 0x0367C: 0x%x\n", data->coupled_seg0_size);
        vg_lite_kernel_print("\n  VG AHB register 0x03680: 0x%x\n", data->coupled_seg0_offset);
    }
    if (data->coupled_seg1_enable) {
        vg_lite_kernel_print("\n  VG AHB register 0x03688: 0x%x\n", data->coupled_seg1_address);
        vg_lite_kernel_print("\n  VG AHB register 0x0368C: 0x%x\n", data->coupled_seg1_size);
        vg_lite_kernel_print("\n  VG AHB register 0x03690: 0x%x\n", data->coupled_seg1_offset);
    }
    vg_lite_kernel_print("\n  VG AHB register 0x03634: 0x%x\n",
                         data->plane1_stream_id | data->sbi_mode | data->start_flag | data->reset_flag
                             | data->consumer1_start_timeout_mode | data->consumer1_request_timeout_mode
                             | data->consumer1_consumer_id);
#endif

    return VG_LITE_SUCCESS;
}

static vg_lite_error_t do_flexa_set_producer0_coupled_segment(vg_lite_kernel_flexa_info_t* data)
{
    uint32_t value = 0;

    /* HW doc sequence for coupled segment (must follow exactly):
     * 1. gcregFlexaDistributionControl (0x03604): enable coupled segment FIRST.
     * 2. base regs: 0x03640 (addr) / 0x03644 (count) / 0x03648 (size) / 0x0364C (offset).
     * 3. coupled segment regs: 0x03698/9C/A0 (addr/size/offset).
     * 4. Control (0x03650) to start the stream LAST.
     * Step 5 (trigger FE) is done by vg_lite_flexa_enable() outside the kernel. */

    /* Step 1 */
    value = vg_lite_hal_peek(0x03604);
    value &= ~(1u << 6);
    if (data->coupled_seg0_enable)
        value |= (1u << 6);
    vg_lite_hal_poke(0x03604, value);

    /* Step 2 */
    vg_lite_hal_poke(0x03640, data->segment_address);
    vg_lite_hal_poke(0x03644, data->segment_count);
    vg_lite_hal_poke(0x03648, data->segment_size);
    vg_lite_hal_poke(0x0364C, data->segment_offset);

    /* Step 3 */
    if (data->coupled_seg0_enable) {
        vg_lite_hal_poke(0x03698, data->coupled_seg0_address);
        vg_lite_hal_poke(0x0369C, data->coupled_seg0_size);
        vg_lite_hal_poke(0x036A0, data->coupled_seg0_offset);
    }

    /* Step 4: control LAST to start the stream */
    vg_lite_hal_poke(0x03650, data->plane1_stream_id | data->sbi_mode | data->start_flag | data->reset_flag
                                  | data->producer0_start_timeout_mode | data->producer0_request_timeout_mode
                                  | data->producer0_consumer_id);

#if gcdVG_ENABLE_DUMP_AHB_REGISTER
    vg_lite_kernel_print("\n  VG AHB register 0x03604: 0x%x\n", value);
    vg_lite_kernel_print("\n  VG AHB register 0x03640: 0x%x\n", data->segment_address);
    vg_lite_kernel_print("\n  VG AHB register 0x03644: 0x%x\n", data->segment_count);
    vg_lite_kernel_print("\n  VG AHB register 0x03648: 0x%x\n", data->segment_size);
    vg_lite_kernel_print("\n  VG AHB register 0x0364C: 0x%x\n", data->segment_offset);
    if (data->coupled_seg0_enable) {
        vg_lite_kernel_print("\n  VG AHB register 0x03698: 0x%x\n", data->coupled_seg0_address);
        vg_lite_kernel_print("\n  VG AHB register 0x0369C: 0x%x\n", data->coupled_seg0_size);
        vg_lite_kernel_print("\n  VG AHB register 0x036A0: 0x%x\n", data->coupled_seg0_offset);
    }
    vg_lite_kernel_print("\n  VG AHB register 0x03650: 0x%x\n",
                         data->plane1_stream_id | data->sbi_mode | data->start_flag | data->reset_flag
                             | data->producer0_start_timeout_mode | data->producer0_request_timeout_mode
                             | data->producer0_consumer_id);
#endif

    return VG_LITE_SUCCESS;
}

static vg_lite_error_t do_flexa_set_producer_address(vg_lite_kernel_flexa_info_t* data)
{
    vg_lite_hal_poke(0x03640, data->segment_address);

    vg_lite_hal_poke(0x03644, data->segment_count);

    vg_lite_hal_poke(0x0364C, data->segment_offset);

    vg_lite_hal_poke(0x03648, data->segment_size);

    vg_lite_hal_poke(0x03650, data->plane1_stream_id | data->sbi_mode | data->start_flag | data->reset_flag
                                  | data->producer0_start_timeout_mode | data->producer0_request_timeout_mode
                                  | data->producer0_consumer_id);

#if gcdVG_ENABLE_DUMP_AHB_REGISTER
    vg_lite_kernel_print("VG_FLEXA register 0x03640, producer0_set: %d, producer0_set: 0x%x\n", data->segment_address);
    vg_lite_kernel_print("\n  VG AHB register 0x03640: 0x%x\n", data->segment_address);

    vg_lite_kernel_print("VG_FLEXA register 0x03644, producer0_segment_count: %d\n", data->segment_count);
    vg_lite_kernel_print("\n  VG AHB register 0x03644: 0x%x\n", data->segment_count);

    vg_lite_kernel_print("VG_FLEXA register 0x0364C, producer0_segment_offset: %d\n", data->segment_offset);
    vg_lite_kernel_print("\n  VG AHB register 0x0364C: 0x%x\n", data->segment_offset);

    vg_lite_kernel_print("VG_FLEXA register 0x03648, consumer0_segment_size: %d\n", data->segment_size);
    vg_lite_kernel_print("\n  VG AHB register 0x03648: 0x%x\n", data->segment_size);

    vg_lite_kernel_print(
        "VG_FLEXA register 0x03650, stream_id: %d, sbi_mode: %d, start_flag: %d, stop_flag: %d, reset_flag: %d\n",
        data->plane1_stream_id, data->sbi_mode, data->start_flag, data->stop_flag, data->reset_flag);
    vg_lite_kernel_print(
        "VG_FLEXA register 0x03650, producer0_start_timeout_mode: %d, producer0_request_timeout_mode: %d, "
        "producer0_consumer_id: %d\n",
        data->producer0_start_timeout_mode, data->producer0_request_timeout_mode, data->producer0_consumer_id);
    vg_lite_kernel_print("\n  VG AHB register 0x03650: 0x%x\n",
                         data->plane1_stream_id | data->sbi_mode | data->start_flag | data->reset_flag
                             | data->producer0_start_timeout_mode | data->producer0_request_timeout_mode
                             | data->producer0_consumer_id);
#endif
    return VG_LITE_SUCCESS;
}

static vg_lite_error_t do_flexa_set_producer1_address(vg_lite_kernel_flexa_info_t* data)
{
    vg_lite_hal_poke(0x0365C, data->segment_address);

    vg_lite_hal_poke(0x03660, data->segment_count);

    vg_lite_hal_poke(0x03668, data->segment_offset);

    vg_lite_hal_poke(0x03664, data->segment_size);

    vg_lite_hal_poke(0x0366C, data->stream_id | data->sbi_mode | data->start_flag | data->reset_flag
                                  | data->producer1_start_timeout_mode | data->producer1_request_timeout_mode
                                  | data->producer1_consumer_id);

    return VG_LITE_SUCCESS;
}

static vg_lite_error_t do_flexa_disable(vg_lite_kernel_flexa_info_t* data)
{
    vg_lite_hal_poke(0x0520, data->sync_mode);

    return VG_LITE_SUCCESS;
}

static vg_lite_error_t do_flexa_stop_consumer(vg_lite_kernel_flexa_info_t* data)
{
    unsigned int value = 0;
    value              = vg_lite_hal_peek(0x03618);
    value &= ~(1u << 9);
    vg_lite_hal_poke(0x03618, value | data->stop_flag);
#if gcdVG_ENABLE_DUMP_AHB_REGISTER
    vg_lite_kernel_print("\n  VG AHB register 0x03618: 0x%x\n", value | data->stop_flag);
#endif
    value = 0;
    value = vg_lite_hal_peek(0x03634);
    value &= ~(1u << 9);
    vg_lite_hal_poke(0x03634, value | data->stop_flag);
#if gcdVG_ENABLE_DUMP_AHB_REGISTER
    vg_lite_kernel_print("\n  VG AHB register 0x03634: 0x%x\n", value | data->stop_flag);
#endif
    return VG_LITE_SUCCESS;
}

static vg_lite_error_t do_flexa_stop_producer(vg_lite_kernel_flexa_info_t* data)
{
    uint32_t value = 0;
    value          = vg_lite_hal_peek(0x03650);
    value &= ~(1u << 9);
    vg_lite_hal_poke(0x03650, value | data->stop_flag);

    value          = vg_lite_hal_peek(0x0366C);
    value &= ~(1u << 9);
    vg_lite_hal_poke(0x0366C, value | data->stop_flag);
#if gcdVG_ENABLE_DUMP_AHB_REGISTER
    vg_lite_kernel_print("\n  VG AHB register 0x03650: 0x%x\n", value | data->stop_flag);
    vg_lite_kernel_print("\n  VG AHB register 0x0366C: 0x%x\n", value | data->stop_flag);
#endif
    return VG_LITE_SUCCESS;
}
#endif

static vg_lite_error_t do_query_mem(vg_lite_kernel_mem_t* data)
{
    vg_lite_error_t error = VG_LITE_SUCCESS;
    error                 = vg_lite_hal_query_mem(data);

    return error;
}

#if gcdVG_ENABLE_COMMAND_BUFFER_CACHE
static vg_lite_error_t do_execute_backup_command(vg_lite_kernel_cmdcache_t* data)
{
    vg_lite_kernel_wait_t wait;
    vg_lite_error_t       error = VG_LITE_SUCCESS;

    vg_lite_set_gpu_execute_state(VG_LITE_GPU_RUN);
    wait.timeout_ms = 5000;
    wait.event_mask = (uint32_t)~0;
    wait.reset_type = RESTORE_ALL_COMMAND;

    /* submit command to GPU. */
    vg_lite_hal_barrier();
    vg_lite_hal_poke(VG_LITE_HW_CMDBUF_ADDRESS, data->physical);
    vg_lite_hal_poke(VG_LITE_HW_CMDBUF_SIZE, (data->size + 7) / 8);

    error = do_wait(&wait);
    return error;
}
#endif

#if gcdVG_ENABLE_DELAY_RESUME
static vg_lite_error_t set_delay_resume(vg_lite_kernel_delay_resume_t* data)
{
    delay_resume = data->set_delay_resume;

    return VG_LITE_SUCCESS;
}

static int do_query_delay_resume(void)
{
    if (delay_resume == 1) {
        /* Reset delay resume to 0 after query*/
        delay_resume = 0;
        return 1;
    }
    else
        return 0;
}

static int set_gpu_clock_state(vg_lite_kernel_gpu_clock_state_t* gpu_state)
{
#ifdef __ZEPHYR__
    vg_lite_gpu_execute_state_t state = gpu_state->state;
    vg_lite_set_gpu_clock_state(state);
#endif
    return VG_LITE_SUCCESS;
}
#endif

static vg_lite_error_t do_map_memory(vg_lite_kernel_map_memory_t* data)
{
    vg_lite_error_t error = VG_LITE_SUCCESS;
    error                 = vg_lite_hal_map_memory(data);

    return error;
}

static vg_lite_error_t do_unmap_memory(vg_lite_kernel_unmap_memory_t* data)
{
    vg_lite_error_t error = VG_LITE_SUCCESS;
    error                 = vg_lite_hal_unmap_memory(data);

    return error;
}

static vg_lite_error_t do_cache(vg_lite_kernel_cache_t* data)
{
    vg_lite_error_t error = VG_LITE_SUCCESS;
    error                 = vg_lite_hal_operation_cache(data->memory_handle, data->cache_op);

    return error;
}

static vg_lite_error_t do_export_memory(vg_lite_kernel_export_memory_t* data)
{
    vg_lite_error_t error = VG_LITE_SUCCESS;

    error = vg_lite_hal_memory_export(&data->fd);

    return error;
}

static vg_lite_error_t do_get_running_time(vg_lite_kernel_hardware_running_time_t* data)
{
    vg_lite_error_t error = VG_LITE_SUCCESS;
#if gcdVG_RECORD_HARDWARE_RUNNING_TIME

#ifdef __linux__
    data->run_time = total_time;
    data->hertz    = HZ;

#elif defined(FREERTOS)
    data->run_time = total_time;
    data->hertz    = 1;

#else
    data->run_time = total_time;
    data->hertz    = 1e6;
#endif

#endif
    return error;
}

vg_lite_error_t record_running_time(void)
{
    vg_lite_error_t error = VG_LITE_SUCCESS;

#if gcdVG_RECORD_HARDWARE_RUNNING_TIME

#ifdef __linux__
    end_time    = jiffies;
    period_time = jiffies_to_msecs(end_time - start_time);
    total_time += period_time;
    timming_flag = 0;
    // printk("GPU hardware running period time: %ld ms\n", period_time);
    // printk("GPU hardware running total time: %ld ms\n", total_time);

#elif defined(FREERTOS)

#ifdef VSI_M33_FREERTOS
    end_time    = get_run_time_counter_us();
    period_time = end_time - start_time;
    // printf("hw cost time : %.3f ms\n", (float)period_time/1000.0);
    total_time += period_time;
    timming_flag = 0;
#else
    end_time    = xTaskGetTickCount();
    period_time = (end_time - start_time) * portTICK_PERIOD_MS;
    total_time += period_time;
    timming_flag = 0;
#endif  // VSI_M33_FREERTOS

#else
    gettimeofday(&end_time, NULL);
    period_time = (end_time.tv_sec - start_time.tv_sec) * 1e6 + end_time.tv_usec - start_time.tv_usec;
    total_time += period_time;
    timming_flag = 0;
#endif

#endif

    return error;
}

static void soft_reset(void)
{
    vg_lite_hw_clock_control_t value;
    value.data = vg_lite_hal_peek(VG_LITE_HW_CLOCK_CONTROL);

    /* Perform a soft reset. */
    value.control.isolate = 1;
    vg_lite_hal_poke(VG_LITE_HW_CLOCK_CONTROL, value.data);
    value.control.soft_reset = 1;
    vg_lite_hal_poke(VG_LITE_HW_CLOCK_CONTROL, value.data);
    vg_lite_hal_delay(5);
    value.control.soft_reset = 0;
    vg_lite_hal_poke(VG_LITE_HW_CLOCK_CONTROL, value.data);
    value.control.isolate = 0;
    vg_lite_hal_poke(VG_LITE_HW_CLOCK_CONTROL, value.data);
}

vg_lite_error_t vg_lite_kernel(vg_lite_kernel_command_t command, void* data)
{
    /* Dispatch on command. */
    switch (command) {
    case VG_LITE_INITIALIZE:
        /* Initialize the context. */
        return do_initialize(data);

    case VG_LITE_TERMINATE:
        /* Terminate the context. */
        return do_terminate(data);

    case VG_LITE_ALLOCATE:
        /* Allocate contiguous memory. */
        return do_allocate(data);

    case VG_LITE_FREE:
        /* Free contiguous memory. */
        return do_free(data);

    case VG_LITE_SUBMIT:
        /* Submit a command buffer. */
        return do_submit(data);

    case VG_LITE_WAIT:
        /* Wait for the GPU. */
        return do_wait(data);

    case VG_LITE_RESET:
        /* Reset the GPU. */
        return do_reset(data);

    case VG_LITE_DEBUG:
        /* Perform debugging features. */
        return do_debug();

    case VG_LITE_MAP:
        /* Map some memory. */
        return do_map(data);

    case VG_LITE_UNMAP:
        /* Unmap some memory. */
        return do_unmap(data);

        /* Get register info. */
    case VG_LITE_CHECK:
        /* Get register value. */
        return do_peek(data);

#if gcFEATURE_VG_MESH_FOR_FRAME
    case VG_LITE_SET_TARGET_MESH_CONTROL:
        return do_target_mesh_set_control(data);

    case VG_LITE_SET_TARGET_MESH_W_H:
        return do_target_mesh_set_w_h(data);
#endif

#if gcFEATURE_VG_FLEXA
    case VG_LITE_FLEXA_DISABLE:
        /* Write register value. */
        return do_flexa_disable(data);

    case VG_LITE_FLEXA_ENABLE:
        /* Write register value. */
        return do_flexa_enable(data);

    case VG_LITE_FLEXA_STOP_CONSUMER:
        /* Write register value. */
        return do_flexa_stop_consumer(data);

    case VG_LITE_FLEXA_STOP_PRODUCER:
        /* Write register value. */
        return do_flexa_stop_producer(data);

    case VG_LITE_FLEXA_SET_CONSUMER0_ADDRESS:
        /* Write register value. */
        return do_flexa_set_consumer0_address(data);

    case VG_LITE_FLEXA_SET_CONSUMER1_ADDRESS:
        /* Write register value. */
        return do_flexa_set_consumer1_address(data);

    case VG_LITE_FLEXA_SET_PRODUCER_ADDRESS:
        /* Write register value. */
        return do_flexa_set_producer_address(data);

    case VG_LITE_FLEXA_SET_PRODUCER1_ADDRESS:
        /* Write register value. */
        return do_flexa_set_producer1_address(data);

    case VG_LITE_FLEXA_SET_DISTRIBUTE_CONSUMER1:
        /* Write register value. */
        return do_flexa_set_distribute_consumer1(data);

    case VG_LITE_FLEXA_SET_DISTRIBUTE_CONSUMER0:
        /* Write register value. */
        return do_flexa_set_distribute_consumer0(data);
    case VG_LITE_FLEXA_SET_CONSUMER1_COUPLED_SEGMENT:
        /* Write register value. */
        return do_flexa_set_consumer1_coupled_segment(data);
    case VG_LITE_FLEXA_SET_PRODUCER0_COUPLED_SEGMENT:
        /* Write register value. */
        return do_flexa_set_producer0_coupled_segment(data);
    case VG_LITE_FLEXA_SET_TARGET_W_H:
        /* Write register value. */
        return do_flexa_set_target_w_h(data);
#endif

    case VG_LITE_QUERY_MEM:
        return do_query_mem(data);

    case VG_LITE_MAP_MEMORY:
        /* Map memory to user */
        return do_map_memory(data);

    case VG_LITE_UNMAP_MEMORY:
        /* Unmap memory to user */
        return do_unmap_memory(data);

    case VG_LITE_CLOSE:
        return do_gpu_close();

    case VG_LITE_CACHE:
        return do_cache(data);

    case VG_LITE_EXPORT_MEMORY:
        return do_export_memory(data);

    case VG_LITE_RECORD_RUNNING_TIME:
        return do_get_running_time(data);

#if gcdVG_ENABLE_DELAY_RESUME
    case VG_LITE_SET_DELAY_RESUME:
        return set_delay_resume(data);

    case VG_LITE_QUERY_DELAY_RESUME:
        return do_query_delay_resume();

    case VG_LITE_SET_GPU_CLOCK_STATE:
        return set_gpu_clock_state(data);
#endif

#if gcdVG_ENABLE_COMMAND_BUFFER_CACHE
    case VG_LITE_EXECUTE_BACKUP_COMMAND:
        return do_execute_backup_command(data);
#endif

    default:
        break;
    }

    /* Invalid command. */
    return VG_LITE_INVALID_ARGUMENT;
}
