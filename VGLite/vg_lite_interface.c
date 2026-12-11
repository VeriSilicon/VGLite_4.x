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

#include <string.h>

#include "vg_lite_interface.h"

/* Device lifecycle
 * ***********************************************************************************************************************/

vg_lite_error_t vglite_kernel_initialize(vg_lite_kernel_initialize_t* init)
{
    if (init == NULL)
        return VG_LITE_INVALID_ARGUMENT;
    return vg_lite_kernel(VG_LITE_INITIALIZE, init);
}

vg_lite_error_t vglite_kernel_terminate(vg_lite_kernel_context_t* ctx)
{
    vg_lite_kernel_terminate_t term;

    term.context = ctx;
    return vg_lite_kernel(VG_LITE_TERMINATE, &term);
}

vg_lite_error_t vglite_kernel_reset(vg_lite_kernel_context_t* ctx, vg_lite_uint32_t delay_resume_flag)
{
    vg_lite_kernel_reset_t reset;

    reset.context           = ctx;
    reset.delay_resume_flag = delay_resume_flag;
    return vg_lite_kernel(VG_LITE_RESET, &reset);
}

vg_lite_error_t vglite_kernel_check(vg_lite_uint32_t reg_addr, vg_lite_uint32_t* out_reg_value)
{
    vg_lite_kernel_info_t info;
    vg_lite_error_t       error;

    info.addr = reg_addr;
    info.reg  = 0;
    error     = vg_lite_kernel(VG_LITE_CHECK, &info);
    if (error == VG_LITE_SUCCESS && out_reg_value)
        *out_reg_value = info.reg;
    return error;
}

/* GPU memory management
 * ******************************************************************************************************************/

vg_lite_error_t vglite_kernel_allocate(vg_lite_uint32_t bytes, vg_lite_int32_t contiguous, vg_lite_vidmem_pool_t pool,
                                       vg_lite_uint32_t type, vg_lite_uint32_t alignment, vglite_mem_t* out)
{
    vg_lite_kernel_allocate_t mem;
    vg_lite_error_t           error;
    (void)type;
    (void)alignment;

    if (out == NULL)
        return VG_LITE_INVALID_ARGUMENT;

    memset(&mem, 0, sizeof(mem));
    mem.bytes      = bytes;
    mem.contiguous = contiguous;
    mem.pool       = pool;

    error = vg_lite_kernel(VG_LITE_ALLOCATE, &mem);
    if (error != VG_LITE_SUCCESS)
        return error;

    out->logical     = mem.memory;
    out->gpu_address = mem.memory_gpu;
    out->bytes       = mem.bytes;
    out->handle      = mem.memory_handle;
    return VG_LITE_SUCCESS;
}

vg_lite_error_t vglite_kernel_free(void* handle)
{
    vg_lite_kernel_free_t f;

    if (handle == NULL)
        return VG_LITE_SUCCESS;

    f.memory_handle = handle;
    return vg_lite_kernel(VG_LITE_FREE, &f);
}

vg_lite_error_t vglite_kernel_map(vg_lite_uint32_t flags, void* logical, vg_lite_uint32_t physical,
                                  vg_lite_uint32_t bytes, vg_lite_int32_t dma_buf_fd, vglite_mem_t* out)
{
    vg_lite_kernel_map_t map;
    vg_lite_error_t      error;

    if (out == NULL)
        return VG_LITE_INVALID_ARGUMENT;

    memset(&map, 0, sizeof(map));
    map.flags      = flags;
    map.bytes      = bytes;
    map.logical    = logical;
    map.physical   = physical;
    map.dma_buf_fd = dma_buf_fd;

    error = vg_lite_kernel(VG_LITE_MAP, &map);
    if (error != VG_LITE_SUCCESS)
        return error;

    out->logical     = logical;
    out->gpu_address = map.memory_gpu;
    out->bytes       = bytes;
    out->handle      = map.memory_handle;
    return VG_LITE_SUCCESS;
}

vg_lite_error_t vglite_kernel_unmap(void* handle)
{
    vg_lite_kernel_unmap_t unmap;

    if (handle == NULL)
        return VG_LITE_SUCCESS;

    unmap.memory_handle = handle;
    return vg_lite_kernel(VG_LITE_UNMAP, &unmap);
}

vg_lite_error_t vglite_kernel_map_memory(vg_lite_uint32_t physical, vg_lite_uint32_t bytes, void** out_logical)
{
    vg_lite_kernel_map_memory_t mm;
    vg_lite_error_t             error;

    memset(&mm, 0, sizeof(mm));
    mm.bytes    = bytes;
    mm.physical = physical;
    mm.logical  = NULL;

    error = vg_lite_kernel(VG_LITE_MAP_MEMORY, &mm);
    if (error == VG_LITE_SUCCESS && out_logical)
        *out_logical = mm.logical;
    return error;
}

vg_lite_error_t vglite_kernel_unmap_memory(void* logical, vg_lite_uint32_t bytes)
{
    vg_lite_kernel_unmap_memory_t um;

    if (logical == NULL)
        return VG_LITE_SUCCESS;

    um.bytes   = bytes;
    um.logical = logical;
    return vg_lite_kernel(VG_LITE_UNMAP_MEMORY, &um);
}

vg_lite_error_t vglite_kernel_wrap_user_memory(vg_lite_uint32_t physical, vg_lite_uint32_t size, vg_lite_uint32_t flag,
                                               vg_lite_uint32_t type, vglite_mem_t* out)
{
    vg_lite_error_t error;

    (void)flag;
    (void)type;

    if (out == NULL)
        return VG_LITE_INVALID_ARGUMENT;

    error = vglite_kernel_map_memory(physical, size, &out->logical);
    if (error != VG_LITE_SUCCESS)
        return error;

    out->gpu_address = physical;
    out->bytes       = size;
    out->handle      = NULL;
    return VG_LITE_SUCCESS;
}

vg_lite_error_t vglite_kernel_query_mem(vg_lite_vidmem_pool_t pool, vg_lite_uint32_t* out_free_bytes)
{
    vg_lite_kernel_mem_t mem;
    vg_lite_error_t      error;

    memset(&mem, 0, sizeof(mem));
    mem.pool = pool;

    error = vg_lite_kernel(VG_LITE_QUERY_MEM, &mem);
    if (error == VG_LITE_SUCCESS && out_free_bytes)
        *out_free_bytes = mem.bytes;
    return error;
}

vg_lite_error_t vglite_kernel_cache(vg_lite_cache_op_t op, void* handle)
{
    vg_lite_kernel_cache_t cache;

    cache.cache_op      = op;
    cache.memory_handle = handle;
    return vg_lite_kernel(VG_LITE_CACHE, &cache);
}

/* Command submission and synchronization
 * *************************************************************************************************/

vg_lite_error_t vglite_kernel_submit(vg_lite_kernel_context_t* ctx, void* cmd_buffer, vg_lite_uint32_t bytes,
                                     vg_lite_uint32_t command_id)
{
    vg_lite_kernel_submit_t submit;

    submit.context      = ctx;
    submit.commands     = cmd_buffer;
    submit.command_size = bytes;
    submit.command_id   = command_id;
    return vg_lite_kernel(VG_LITE_SUBMIT, &submit);
}

vg_lite_error_t vglite_kernel_wait(vg_lite_kernel_context_t* ctx, vg_lite_uint32_t timeout_ms,
                                   vg_lite_uint32_t event_mask, vg_lite_uint32_t* out_event_got,
                                   vg_lite_gpu_reset_type_t* out_reset_type)
{
    vg_lite_kernel_wait_t wait;
    vg_lite_error_t       error;

    wait.context    = ctx;
    wait.timeout_ms = timeout_ms;
    wait.event_mask = event_mask;
    wait.event_got  = 0;
    wait.reset_type = RESTORE_ALL_COMMAND;

    error = vg_lite_kernel(VG_LITE_WAIT, &wait);
    if (out_event_got)
        *out_event_got = wait.event_got;
    if (out_reset_type)
        *out_reset_type = wait.reset_type;
    return error;
}

/* Power, clock and status
 * ****************************************************************************************************************/

vg_lite_error_t vglite_kernel_set_gpu_clock_state(vg_lite_uint32_t state)
{
    vg_lite_kernel_gpu_clock_state_t s;

    s.state = state;
    return vg_lite_kernel(VG_LITE_SET_GPU_CLOCK_STATE, &s);
}

vg_lite_error_t vglite_kernel_record_running_time(unsigned long* out_run_time, vg_lite_int32_t* out_hertz)
{
    vg_lite_kernel_hardware_running_time_t t;
    vg_lite_error_t                        error;

    memset(&t, 0, sizeof(t));
    error = vg_lite_kernel(VG_LITE_RECORD_RUNNING_TIME, &t);
    if (error == VG_LITE_SUCCESS) {
        if (out_run_time)
            *out_run_time = t.run_time;
        if (out_hertz)
            *out_hertz = t.hertz;
    }
    return error;
}

vg_lite_error_t vglite_kernel_query_delay_resume(vg_lite_uint32_t set_flag, vg_lite_uint32_t* out_query_flag)
{
    vg_lite_kernel_delay_resume_t dr;
    vg_lite_error_t               error;

    dr.set_delay_resume   = set_flag;
    dr.query_delay_resume = 0;

    error = vg_lite_kernel(VG_LITE_QUERY_DELAY_RESUME, &dr);
    if (error == VG_LITE_SUCCESS && out_query_flag)
        *out_query_flag = dr.query_delay_resume;
    return error;
}

/* FLEXA streaming display protocol
 * *******************************************************************************************************/
/*
 * FLEXA commands share a single info struct (vg_lite_kernel_flexa_info_t) with
 * ~29 fields; different commands read different subsets. Callers pre-fill the
 * relevant fields (typically from s_context and flexa_cfg), then invoke the
 * corresponding wrapper below. The wrapper only dispatches to vg_lite_kernel().
 */

vg_lite_error_t vglite_kernel_flexa_enable(vg_lite_kernel_flexa_info_t* info)
{
    if (info == NULL)
        return VG_LITE_INVALID_ARGUMENT;
    return vg_lite_kernel(VG_LITE_FLEXA_ENABLE, info);
}

vg_lite_error_t vglite_kernel_flexa_disable(vg_lite_kernel_flexa_info_t* info)
{
    if (info == NULL)
        return VG_LITE_INVALID_ARGUMENT;
    return vg_lite_kernel(VG_LITE_FLEXA_DISABLE, info);
}

vg_lite_error_t vglite_kernel_flexa_set_target_wh(vg_lite_kernel_flexa_info_t* info)
{
    if (info == NULL)
        return VG_LITE_INVALID_ARGUMENT;
    return vg_lite_kernel(VG_LITE_FLEXA_SET_TARGET_W_H, info);
}

vg_lite_error_t vglite_kernel_flexa_set_producer_address(vg_lite_kernel_flexa_info_t* info)
{
    if (info == NULL)
        return VG_LITE_INVALID_ARGUMENT;
    return vg_lite_kernel(VG_LITE_FLEXA_SET_PRODUCER_ADDRESS, info);
}

vg_lite_error_t vglite_kernel_flexa_set_producer1_address(vg_lite_kernel_flexa_info_t* info)
{
    if (info == NULL)
        return VG_LITE_INVALID_ARGUMENT;
    return vg_lite_kernel(VG_LITE_FLEXA_SET_PRODUCER1_ADDRESS, info);
}

vg_lite_error_t vglite_kernel_flexa_set_consumer1_address(vg_lite_kernel_flexa_info_t* info)
{
    if (info == NULL)
        return VG_LITE_INVALID_ARGUMENT;
    return vg_lite_kernel(VG_LITE_FLEXA_SET_CONSUMER1_ADDRESS, info);
}

vg_lite_error_t vglite_kernel_flexa_set_distribute_consumer0(vg_lite_kernel_flexa_info_t* info)
{
    if (info == NULL)
        return VG_LITE_INVALID_ARGUMENT;
    return vg_lite_kernel(VG_LITE_FLEXA_SET_DISTRIBUTE_CONSUMER0, info);
}

vg_lite_error_t vglite_kernel_flexa_set_distribute_consumer1(vg_lite_kernel_flexa_info_t* info)
{
    if (info == NULL)
        return VG_LITE_INVALID_ARGUMENT;
    return vg_lite_kernel(VG_LITE_FLEXA_SET_DISTRIBUTE_CONSUMER1, info);
}

vg_lite_error_t vglite_kernel_flexa_set_consumer1_coupled_segment(vg_lite_kernel_flexa_info_t* info)
{
    if (info == NULL)
        return VG_LITE_INVALID_ARGUMENT;
    return vg_lite_kernel(VG_LITE_FLEXA_SET_CONSUMER1_COUPLED_SEGMENT, info);
}

vg_lite_error_t vglite_kernel_flexa_set_producer0_coupled_segment(vg_lite_kernel_flexa_info_t* info)
{
    if (info == NULL)
        return VG_LITE_INVALID_ARGUMENT;
    return vg_lite_kernel(VG_LITE_FLEXA_SET_PRODUCER0_COUPLED_SEGMENT, info);
}

vg_lite_error_t vglite_kernel_flexa_stop_consumer(vg_lite_kernel_flexa_info_t* info)
{
    if (info == NULL)
        return VG_LITE_INVALID_ARGUMENT;
    return vg_lite_kernel(VG_LITE_FLEXA_STOP_CONSUMER, info);
}

vg_lite_error_t vglite_kernel_flexa_stop_producer(vg_lite_kernel_flexa_info_t* info)
{
    if (info == NULL)
        return VG_LITE_INVALID_ARGUMENT;
    return vg_lite_kernel(VG_LITE_FLEXA_STOP_PRODUCER, info);
}

/* Legacy interfaces ************************************************************************************/

vg_lite_error_t vglite_kernel_set_target_mesh_wh(vg_lite_uint32_t width, vg_lite_uint32_t height)
{
    vg_lite_kernel_mesh_info_t mesh;

    memset(&mesh, 0, sizeof(mesh));
    mesh.width  = width;
    mesh.height = height;
    return vg_lite_kernel(VG_LITE_SET_TARGET_MESH_W_H, &mesh);
}

vg_lite_error_t vglite_kernel_set_target_mesh_control(vg_lite_uint32_t mesh_control)
{
    vg_lite_kernel_mesh_info_t mesh;

    memset(&mesh, 0, sizeof(mesh));
    mesh.mesh_control = mesh_control;
    return vg_lite_kernel(VG_LITE_SET_TARGET_MESH_CONTROL, &mesh);
}

vg_lite_error_t vglite_kernel_execute_backup_command(vg_lite_uint32_t physical, vg_lite_uint32_t size)
{
    vg_lite_kernel_cmdcache_t data;

    memset(&data, 0, sizeof(data));
    data.physical = physical;
    data.size     = size;
    return vg_lite_kernel(VG_LITE_EXECUTE_BACKUP_COMMAND, &data);
}
