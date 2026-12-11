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

#include "vg_lite_context.h"
#include "vg_lite_interface.h"
#include "vg_lite_command.h"

/* Registers that must ALWAYS be written (never cached) because writing them
 *  triggers hardware pipeline actions beyond simple value latching.
 */
#if (CHIPID == 0x255)
#define VG_LITE_IS_TRIGGER_REG(a) \
    ((a) == 0x0A00 || (a) == 0x0A01 || (a) == 0x0A1B || (a) == 0x0A1F || (a) == 0x0A34 || (a) == 0x0A2D || \
     (a) == 0x0A39 || (a) == 0x0A3A || (a) == 0x0A3D)
#else
#define VG_LITE_IS_TRIGGER_REG(a) \
    ((a) == 0x0A00 || (a) == 0x0A01 || (a) == 0x0A1B || (a) == 0x0A1F || (a) == 0x0A34 || (a) == 0x0A2D)
#endif

/* Inline the common no-overflow fast path; only call the slow path when full. */
#define HANDLE_CMD_OVERFLOW(size, ctx) \
    (((size) < CMDBUF_SIZE(*(ctx))) ? VG_LITE_SUCCESS : handle_cmd_overflow_slow((size), (ctx)))

/* Globals owned by vg_lite.c */
extern vg_lite_context_t s_context;
extern vg_lite_uint32_t  submit_flag;

#if DUMP_LAST_CAPTURE
extern vg_lite_uint8_t last_api_call[LAST_CALL_API_NUMS];
extern vg_lite_uint8_t api_call_nums;
#endif

extern vg_lite_int32_t has_valid_command_buffer(vg_lite_context_t* context);

#if gcFEATURE_VG_MESH_FOR_FRAME
extern vg_lite_error_t mesh_rt_reset(vg_lite_buffer_t* target);
#endif
#if gcFEATURE_VG_SIMPLE_BLT
extern vg_lite_error_t vg_lite_target_mesh_copy(vg_lite_buffer_t* target);
#endif

#if gcFEATURE_VG_MESH_FOR_FRAME || gcFEATURE_VG_FLEXA
static vg_lite_uint32_t mesh_resubmit_regs[] = {
    0x0A10, 0x0A11, 0x0A12, 0x0A13, 0x0AFF, 0x0A5C, 0x0A5D, 0x0A39, 0x0A3A,
};

static vg_lite_void invalidate_mesh_state_cache(vg_lite_context_t* context)
{
    vg_lite_uint32_t i;

    for (i = 0; i < sizeof(mesh_resubmit_regs) / sizeof(mesh_resubmit_regs[0]); i++) {
        context->hw.hw_states[mesh_resubmit_regs[i] & 0xFF].init = 0;
    }
}
#endif

/* Submit the current command buffer to HW and reset the current command buffer offset. */
vg_lite_error_t submit(vg_lite_context_t* context)
{
    vg_lite_error_t error = VG_LITE_SUCCESS;

#if gcdVG_ENABLE_DELAY_RESUME
    vg_lite_uint32_t resume_flag_out = 0;
    vg_lite_int32_t  resume_flag     = vglite_kernel_query_delay_resume(0, &resume_flag_out);
    resume_flag                      = (vg_lite_int32_t)resume_flag_out;

    if (resume_flag == 1) {
        /* Reset GPU. */
        vglite_kernel_reset(&s_context.context, 1);
        printf("Delay resume success! \n");

#ifdef __ZEPHYR__
        /* If delay resume is enabled, power and clock would be turned on during the reset process. */
        /* Disable GPU clocking*/
        vglite_kernel_set_gpu_clock_state(VG_LITE_GPU_STOP);
#endif
    }
#endif

    /* Check if there is a valid context and an allocated command buffer. */
    if (!has_valid_command_buffer(context))
        return VG_LITE_NO_CONTEXT;

    /* Check if there is anything to submit. */
    if (CMDBUF_OFFSET(*context) == 0)
        return VG_LITE_INVALID_ARGUMENT;

    /* Wait if GPU has not completed previous CMD buffer */
    if (submit_flag)
        VG_LITE_RETURN_ERROR(stall(&s_context, 0, (vg_lite_uint32_t)~0));

#if gcFEATURE_VG_MESH_FOR_FRAME
    if (s_context.mesh_mode) {
        if (s_context.mesh_dirty == 0) {
            s_context.mesh_dirty = 1;
            VG_LITE_RETURN_ERROR(vglite_kernel_set_target_mesh_wh(s_context.rtbuffer->width, s_context.rtbuffer->height));
#if DUMP_CAPTURE
            vg_lite_uint32_t mesh_w_h;
            mesh_w_h = s_context.rtbuffer->width | (s_context.rtbuffer->height << 16);
            vglitemDUMP_BUFFER("AHB", 0x530, &mesh_w_h, 0, 4);
#endif
        }
        else {
            printf("Excluding frame bound settings\n");
            return VG_LITE_INVALID_ARGUMENT;
        }

#if gcFEATURE_VG_SIMPLE_BLT
        if (s_context.mesh_mode == VG_LITE_MESH_COPY_INTERNAL) {
            VG_LITE_RETURN_ERROR(vg_lite_target_mesh_copy(s_context.rtbuffer));
        }
#endif
    }
#endif

#if gcFEATURE_VG_FLEXA
    if (s_context.sync_mode) {
        if (s_context.flexa_dirty == 0) {
            vg_lite_kernel_flexa_info_t flexa_data;
            memset(&flexa_data, 0, sizeof(flexa_data));
            s_context.flexa_dirty    = 1;
            flexa_data.target_width  = s_context.rtbuffer->width;
            flexa_data.target_height = s_context.rtbuffer->height;
            VG_LITE_RETURN_ERROR(vglite_kernel_flexa_set_target_wh(&flexa_data));
        }
    }
#endif

    /* Append END command into the command buffer. */
    if (s_context.frame_flag == VG_LITE_FRAME_END_FLAG) {
        /* A interrupt will be received to indicate that the GPU is idle. */
        ((vg_lite_uint32_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[0] = VG_LITE_END(EVENT_FRAME_END);
        ((vg_lite_uint32_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[1] = 0;

#if gcFEATURE_VG_COMMAND_BUFFER_CACHE
        if (context->backup_fb_command_flag && context->fb_finish_flag) {
            ((vg_lite_uint32_t*)(context->fb_command_buffer + context->fb_command_offset))[0] =
                VG_LITE_END(EVENT_FRAME_END);
            ((vg_lite_uint32_t*)(context->fb_command_buffer + context->fb_command_offset))[1] = 0;

            context->fb_command_offset += 8;
            context->fb_finish_flag = 0;
        }
#endif
    }
    else {
        /* A interrupt will be received to indicate that the GPU has completed the current instruction. */
        ((vg_lite_uint32_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[0] = VG_LITE_END(EVENT_END);
        ((vg_lite_uint32_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[1] = 0;

#if gcFEATURE_VG_COMMAND_BUFFER_CACHE
        if (context->backup_fb_command_flag && context->fb_finish_flag) {
            ((vg_lite_uint32_t*)(context->fb_command_buffer + context->fb_command_offset))[0] = VG_LITE_END(EVENT_END);
            ((vg_lite_uint32_t*)(context->fb_command_buffer + context->fb_command_offset))[1] = 0;

            context->fb_command_offset += 8;
            context->fb_finish_flag = 0;
        }
#endif
    }

    s_context.frame_flag = VG_LITE_END_FLAG;

#if DUMP_COMMAND
    if (strncmp(filename, "Commandbuffer", 13)) {
        sprintf(filename, "Commandbuffer_pid%d.txt", getpid());
    }

    fp = fopen(filename, "a");

    if (fp == NULL)
        printf("error!\n");

    fprintf(fp, "Command buffer: 0x%08x, 0x%08x,\n",
            ((vg_lite_uint32_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[0], 0);

    fprintf(fp, "Command buffer addr is : %p,\n", CMDBUF_BUFFER(*context));
    fprintf(fp, "Command buffer offset is : %d,\n", CMDBUF_OFFSET(*context) + 8);

    fclose(fp);
    fp = NULL;
#endif

    CMDBUF_OFFSET(*context) += 8;

    /* Submit the command buffer. */
#if DUMP_LAST_CAPTURE
    // backup command
    context->Physical                    = (size_t)CMDBUF_BUFFER(*context);
    context->last_command_buffer_logical = context->context.command_buffer_logical[CMDBUF_INDEX(*context)];
    context->last_command_size           = CMDBUF_OFFSET(*context);
#endif

    VG_LITE_RETURN_ERROR(vglite_kernel_submit(&context->context, CMDBUF_BUFFER(*context), CMDBUF_OFFSET(*context),
                                              CMDBUF_INDEX(*context)));

    submit_flag = 1;

#if gcFEATURE_VG_MESH_FOR_FRAME || gcFEATURE_VG_FLEXA
    if (s_context.mesh_mode || s_context.sync_mode) {
        invalidate_mesh_state_cache(context);
    }
#endif

#if DUMP_CAPTURE
    vglitemDUMP_BUFFER("command", (size_t)CMDBUF_BUFFER(*context),
                       context->context.command_buffer_logical[CMDBUF_INDEX(*context)], 0, CMDBUF_OFFSET(*context));
    vglitemDUMP("@[commit]");
#endif

    /* Reset command buffer. */
    CMDBUF_OFFSET(*context) = 0;

    return error;
}

/* Wait for the HW to finish the current execution. */
vg_lite_error_t stall(vg_lite_context_t* context, vg_lite_uint32_t time_ms, vg_lite_uint32_t mask)
{
    vg_lite_error_t error;

#if DUMP_CAPTURE
    vglitemDUMP("@[stall]");
#endif

    if (submit_flag == 0)
        return VG_LITE_SUCCESS;

    /* Wait until GPU is ready. */
    error = vglite_kernel_wait(&context->context, (time_ms > 0 ? time_ms : VG_LITE_INFINITE), mask, NULL, NULL);

#if DUMP_LAST_CAPTURE
    if (error == VG_LITE_TIMEOUT) {
        for (vg_lite_int32_t i = 0; i < api_call_nums && i < LAST_CALL_API_NUMS; i++)
            vglitemDUMP_single("%d ", last_api_call);

        vglitemDUMP_BUFFER_single("command", context->Physical, context->last_command_buffer_logical, 0,
                                  context->last_command_size);
    }
    api_call_nums = 0;
#endif

    submit_flag = 0;
#if defined(_WINDLL)
    return VG_LITE_SUCCESS;
#else
    return error;
#endif
}

/* Handle cmd overflow accordingly */
vg_lite_error_t handle_cmd_overflow_slow(vg_lite_uint32_t size, vg_lite_context_t* context)
{
    vg_lite_error_t error;

    if (size >= CMDBUF_SIZE(*context)) {
#if gcFEATURE_VG_SIMPLE_BLT || gcFEATURE_VG_EXTERNAL_DMA_MESH
        if ((s_context.mesh_mode == VG_LITE_MESH_COPY_INTERNAL) || (s_context.mesh_mode == VG_LITE_MESH_COPY_EXTERNAL)) {
            printf("Command buffer size needs increase for sized %d bytes!\n", size);
            return VG_LITE_OUT_OF_RESOURCES;
        }
#endif

        VG_LITE_RETURN_ERROR(submit(context));
        VG_LITE_RETURN_ERROR(stall(context, 0, (vg_lite_uint32_t)~0));

#if gcFEATURE_VG_MESH_FOR_FRAME
        VG_LITE_RETURN_ERROR(mesh_rt_reset(context->rtbuffer));
#endif
    }
    return VG_LITE_SUCCESS;
}

/* Push a state array into current command buffer. */
vg_lite_error_t push_clut(vg_lite_context_t* context, vg_lite_uint32_t address, vg_lite_uint32_t count,
                          vg_lite_uint32_t* data)
{
    vg_lite_uint32_t i;
    vg_lite_error_t  error;

    if (!has_valid_command_buffer(context))
        return VG_LITE_NO_CONTEXT;

    VG_LITE_RETURN_ERROR(HANDLE_CMD_OVERFLOW(CMDBUF_OFFSET(*context) + 8 + VG_LITE_ALIGN(count + 1, 2) * 4, context));

    ((vg_lite_uint32_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[0] = VG_LITE_STATES(count, address);

    for (i = 0; i < count; i++)
        ((vg_lite_uint32_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[1 + i] = data[i];

    if (i % 2 == 0)
        ((vg_lite_uint32_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[1 + i] = VG_LITE_NOP();

#if gcFEATURE_VG_COMMAND_BUFFER_CACHE
    if (context->fb_command_offset + VG_LITE_ALIGN(count + 1, 2) * 4 > CACHE_COMMAND_BUFFER_SIZE) {
        printf("The size of cache is %d bytes, exceeding the capacity of cache buffer(%d bytes)!\n",
               context->fb_command_offset + VG_LITE_ALIGN(count + 1, 2) * 4, CACHE_COMMAND_BUFFER_SIZE);
        printf("Please clear cache or increase cache buffer size!\n");
        return VG_LITE_OUT_OF_MEMORY;
    }

    if (context->backup_fb_command_flag) {
        ((vg_lite_uint32_t*)(context->fb_command_buffer + context->fb_command_offset))[0] =
            VG_LITE_STATES(count, address);

        for (i = 0; i < count; i++)
            ((vg_lite_uint32_t*)(context->fb_command_buffer + context->fb_command_offset))[1 + i] = data[i];

        if (i % 2 == 0)
            ((vg_lite_uint32_t*)(context->fb_command_buffer + context->fb_command_offset))[1 + i] = VG_LITE_NOP();
    }

    context->fb_command_offset += VG_LITE_ALIGN(count + 1, 2) * 4;
#endif

#if DUMP_COMMAND
    {
        vg_lite_uint32_t loops;
        if (strncmp(filename, "Commandbuffer", 13))
            sprintf(filename, "Commandbuffer_pid%d.txt", getpid());

        fp = fopen(filename, "a");

        if (fp == NULL)
            printf("error!\n");

        fprintf(fp, "Command buffer: 0x%08x, ",
                ((vg_lite_uint32_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[0]);

        for (loops = 0; loops < count / 2; loops++) {
            fprintf(fp, "0x%08x,\nCommand buffer: 0x%08x, ",
                    ((vg_lite_uint32_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[(loops + 1) * 2 - 1],
                    ((vg_lite_uint32_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[(loops + 1) * 2]);
        }

        fprintf(fp, "0x%08x,\n",
                ((vg_lite_uint32_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[(loops + 1) * 2 - 1]);

        fclose(fp);
        fp = NULL;
    }
#endif

    CMDBUF_OFFSET(*context) += VG_LITE_ALIGN(count + 1, 2) * 4;

    return VG_LITE_SUCCESS;
}

/**
 * Push multiple consecutive STATE register writes using a single VG_LITE_STATES
 * header.  This is more efficient than individual push_state calls for consecutive
 * registers: fewer function calls, fewer overflow checks, and a more compact
 * encoding in the command buffer.
 *
 * Command buffer cost:  ALIGN(count + 1, 2) * 4  bytes
 * vs  count * 8  bytes with individual push_state calls.
 */
vg_lite_error_t push_states_batch(vg_lite_context_t* context, vg_lite_uint32_t address, vg_lite_uint32_t count,
                                  const vg_lite_uint32_t* data)
{
    vg_lite_uint32_t i;
    vg_lite_uint32_t total_bytes;
    vg_lite_error_t  error;

    if (!has_valid_command_buffer(context))
        return VG_LITE_NO_CONTEXT;

    total_bytes = VG_LITE_ALIGN(count + 1, 2) * 4;
    VG_LITE_RETURN_ERROR(HANDLE_CMD_OVERFLOW(CMDBUF_OFFSET(*context) + 8 + total_bytes, context));

    /* Write the multi-state header. */
    ((vg_lite_uint32_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[0] = VG_LITE_STATES(count, address);

    /* Write data words. */
    for (i = 0; i < count; i++) {
        ((vg_lite_uint32_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[1 + i] = data[i];
    }

    /* Pad to 64-bit alignment with a NOP if needed. */
    if (count % 2 == 0) {
        ((vg_lite_uint32_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[1 + i] = VG_LITE_NOP();
    }

    /* Update per-register state cache for consistency with push_state. */
    for (i = 0; i < count; i++) {
        vg_lite_uint32_t reg = address + i;
        if ((reg >> 8) == 0x0A) {
            vg_lite_uint32_t idx             = reg & 0xFF;
            context->hw.hw_states[idx].state = data[i];
            context->hw.hw_states[idx].init  = 1;
        }
    }

#if gcFEATURE_VG_COMMAND_BUFFER_CACHE
    if (context->fb_command_offset + total_bytes > CACHE_COMMAND_BUFFER_SIZE) {
        printf("The size of cache is %d bytes, exceeding the capacity of cache buffer(%d bytes)!\n",
               context->fb_command_offset + total_bytes, CACHE_COMMAND_BUFFER_SIZE);
        printf("Please clear cache or increase cache buffer size!\n");
        return VG_LITE_OUT_OF_MEMORY;
    }

    if (context->backup_fb_command_flag) {
        ((vg_lite_uint32_t*)(context->fb_command_buffer + context->fb_command_offset))[0] =
            VG_LITE_STATES(count, address);
        for (i = 0; i < count; i++) {
            ((vg_lite_uint32_t*)(context->fb_command_buffer + context->fb_command_offset))[1 + i] = data[i];
        }
        if (count % 2 == 0) {
            ((vg_lite_uint32_t*)(context->fb_command_buffer + context->fb_command_offset))[1 + i] = VG_LITE_NOP();
        }
        context->fb_command_offset += total_bytes;
    }
#endif

#if DUMP_COMMAND
    {
        if (strncmp(filename, "Commandbuffer", 13)) {
            sprintf(filename, "Commandbuffer_pid%d.txt", getpid());
        }
        fp = fopen(filename, "a");
        if (fp == NULL)
            printf("error!\n");
        fprintf(fp, "Command buffer: 0x%08x, ",
                ((vg_lite_uint32_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[0]);
        for (i = 0; i < count; i++) {
            fprintf(fp, "0x%08x, ", ((vg_lite_uint32_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[1 + i]);
        }
        fprintf(fp, "\n");
        fclose(fp);
        fp = NULL;
    }
#endif

    CMDBUF_OFFSET(*context) += total_bytes;

    return VG_LITE_SUCCESS;
}

/* Push a single state command into the current command buffer. */
vg_lite_error_t push_state(vg_lite_context_t* context, vg_lite_uint32_t address, vg_lite_uint32_t data)
{
    vg_lite_error_t error;

    if (!has_valid_command_buffer(context))
        return VG_LITE_NO_CONTEXT;

    /* Per-register state cache: skip write if the GPU register already holds this value.
     * Only cache registers in the 0x0Axx drawing range (index = address & 0xFF, < STATES_COUNT).
     * Register 0x0A1B is a control/trigger register that must always be written.
     * When recording cached commands, always emit to ensure the replay is self-contained.
     */
#if gcFEATURE_VG_COMMAND_BUFFER_CACHE
    if ((address >> 8) == 0x0A && !VG_LITE_IS_TRIGGER_REG(address) && !context->backup_fb_command_flag)
#else
    if ((address >> 8) == 0x0A && !VG_LITE_IS_TRIGGER_REG(address))
#endif
    {
        vg_lite_uint32_t idx = address & 0xFF;
        if (context->hw.hw_states[idx].init && context->hw.hw_states[idx].state == data)
            return VG_LITE_SUCCESS; /* Register already holds this value - skip */

        context->hw.hw_states[idx].state = data;
        context->hw.hw_states[idx].init  = 1;
    }

    VG_LITE_RETURN_ERROR(HANDLE_CMD_OVERFLOW(CMDBUF_OFFSET(*context) + 16, context));

    ((vg_lite_uint32_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[0] = VG_LITE_STATE(address);
    ((vg_lite_uint32_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[1] = data;

#if gcFEATURE_VG_COMMAND_BUFFER_CACHE
    if (context->fb_command_offset + 8 > CACHE_COMMAND_BUFFER_SIZE) {
        printf("The size of cache is %d bytes, exceeding the capacity of cache buffer(%d bytes)!\n",
               context->fb_command_offset + 8, CACHE_COMMAND_BUFFER_SIZE);
        printf("Please clear cache or increase cache buffer size!\n");
        return VG_LITE_OUT_OF_MEMORY;
    }

    if (context->backup_fb_command_flag) {
        ((vg_lite_uint32_t*)(context->fb_command_buffer + context->fb_command_offset))[0] = VG_LITE_STATE(address);
        ((vg_lite_uint32_t*)(context->fb_command_buffer + context->fb_command_offset))[1] = data;

        if (s_context.fb_command_buffer_end->special_register_address
            && address == s_context.fb_command_buffer_end->special_register_address)
            s_context.fb_command_buffer_end->special_register_offset_start = context->fb_command_offset;

        context->fb_command_offset += 8;
    }
#endif

#if DUMP_COMMAND
    if (strncmp(filename, "Commandbuffer", 13)) {
        sprintf(filename, "Commandbuffer_pid%d.txt", getpid());
    }

    fp = fopen(filename, "a");

    if (fp == NULL)
        printf("error!\n");

    fprintf(fp, "Command buffer: 0x%08x, 0x%08x,\n",
            ((vg_lite_uint32_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[0],
            ((vg_lite_uint32_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[1]);

    fclose(fp);
    fp = NULL;
#endif

    CMDBUF_OFFSET(*context) += 8;

    return VG_LITE_SUCCESS;
}

/* Push a single state command with given address. */
vg_lite_error_t push_state_ptr(vg_lite_context_t* context, vg_lite_uint32_t address, vg_lite_void* data_ptr)
{
    vg_lite_error_t  error;
    vg_lite_uint32_t data = *(vg_lite_uint32_t*)data_ptr;

    if (!has_valid_command_buffer(context))
        return VG_LITE_NO_CONTEXT;

    /* Per-register state cache: same logic as push_state. */
#if gcFEATURE_VG_COMMAND_BUFFER_CACHE
    if ((address >> 8) == 0x0A && !VG_LITE_IS_TRIGGER_REG(address) && !context->backup_fb_command_flag)
#else
    if ((address >> 8) == 0x0A && !VG_LITE_IS_TRIGGER_REG(address))
#endif
    {
        vg_lite_uint32_t idx = address & 0xFF;
        if (context->hw.hw_states[idx].init && context->hw.hw_states[idx].state == data)
            return VG_LITE_SUCCESS; /* Register already holds this value - skip */

        context->hw.hw_states[idx].state = data;
        context->hw.hw_states[idx].init  = 1;
    }

    VG_LITE_RETURN_ERROR(HANDLE_CMD_OVERFLOW(CMDBUF_OFFSET(*context) + 16, context));

    ((vg_lite_uint32_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[0] = VG_LITE_STATE(address);
    ((vg_lite_uint32_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[1] = data;

#if gcFEATURE_VG_COMMAND_BUFFER_CACHE
    if (context->fb_command_offset + 8 > CACHE_COMMAND_BUFFER_SIZE) {
        printf("The size of cache is %d bytes, exceeding the capacity of cache buffer(%d bytes)!\n",
               context->fb_command_offset + 8, CACHE_COMMAND_BUFFER_SIZE);
        printf("Please clear cache or increase cache buffer size!\n");
        return VG_LITE_OUT_OF_MEMORY;
    }

    if (context->backup_fb_command_flag) {
        ((vg_lite_uint32_t*)(context->fb_command_buffer + context->fb_command_offset))[0] = VG_LITE_STATE(address);
        ((vg_lite_uint32_t*)(context->fb_command_buffer + context->fb_command_offset))[1] = data;

        if (s_context.fb_command_buffer_end->special_register_address
            && address == s_context.fb_command_buffer_end->special_register_address)
            s_context.fb_command_buffer_end->special_register_offset_start = context->fb_command_offset;

        context->fb_command_offset += 8;
    }
#endif

#if DUMP_COMMAND
    if (strncmp(filename, "Commandbuffer", 13))
        sprintf(filename, "Commandbuffer_pid%d.txt", getpid());

    fp = fopen(filename, "a");

    if (fp == NULL)
        printf("error!\n");
    fprintf(fp, "Command buffer: 0x%08x, 0x%08x,\n",
            ((vg_lite_uint32_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[0],
            ((vg_lite_uint32_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[1]);

    fclose(fp);
    fp = NULL;
#endif
    CMDBUF_OFFSET(*context) += 8;

    return VG_LITE_SUCCESS;
}

/* Push a "call" command into the current command buffer. */
vg_lite_error_t push_call(vg_lite_context_t* context, vg_lite_uint32_t address, vg_lite_uint32_t bytes)
{
    vg_lite_error_t error;

    if (!has_valid_command_buffer(context))
        return VG_LITE_NO_CONTEXT;

    VG_LITE_RETURN_ERROR(HANDLE_CMD_OVERFLOW(CMDBUF_OFFSET(*context) + 16, context));

    ((vg_lite_uint32_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[0] = VG_LITE_CALL((bytes + 7) / 8);
    ((vg_lite_uint32_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[1] = address;

#if gcFEATURE_VG_COMMAND_BUFFER_CACHE
    if (context->fb_command_offset + 8 > CACHE_COMMAND_BUFFER_SIZE) {
        printf("The size of cache is %d bytes, exceeding the capacity of cache buffer(%d bytes)!\n",
               context->fb_command_offset + 8, CACHE_COMMAND_BUFFER_SIZE);
        printf("Please clear cache or increase cache buffer size!\n");
        return VG_LITE_OUT_OF_MEMORY;
    }

    if (context->backup_fb_command_flag) {
        ((vg_lite_uint32_t*)(context->fb_command_buffer + context->fb_command_offset))[0] =
            VG_LITE_CALL((bytes + 7) / 8);
        ((vg_lite_uint32_t*)(context->fb_command_buffer + context->fb_command_offset))[1] = address;

        context->fb_command_offset += 8;
    }
#endif

#if DUMP_COMMAND
    if (strncmp(filename, "Commandbuffer", 13)) {
        sprintf(filename, "Commandbuffer_pid%d.txt", getpid());
    }

    fp = fopen(filename, "a");

    if (fp == NULL)
        printf("error!\n");
    fprintf(fp, "Command buffer: 0x%08x, 0x%08x,\n",
            ((vg_lite_uint32_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[0],
            ((vg_lite_uint32_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[1]);

    fclose(fp);
    fp = NULL;
#endif

    CMDBUF_OFFSET(*context) += 8;

#if !gcFEATURE_VG_CMD_CALL_FIX_DISABLE
    VG_LITE_RETURN_ERROR(push_stall(&s_context, 0x10));
#endif

    return VG_LITE_SUCCESS;
}

/* Push a data array into the current command buffer. */
vg_lite_error_t push_data(vg_lite_context_t* context, vg_lite_uint32_t size, vg_lite_void* data)
{
    vg_lite_error_t  error;
    vg_lite_uint32_t bytes = VG_LITE_ALIGN(size, 8);

    if (!has_valid_command_buffer(context))
        return VG_LITE_NO_CONTEXT;

    VG_LITE_RETURN_ERROR(HANDLE_CMD_OVERFLOW(CMDBUF_OFFSET(*context) + 16 + bytes, context));

    /* Command buffer size must be at least data size "bytes" plus header and END command */
    if ((bytes + 16) > CMDBUF_SIZE(*context)) {
        printf("Command buffer size needs increase for data sized %d bytes!\n", (vg_lite_int32_t)(bytes + 16));
        return VG_LITE_OUT_OF_RESOURCES;
    }

    ((uint64_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[(bytes >> 3)] = 0;
    ((vg_lite_uint32_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[0]    = VG_LITE_DATA((bytes >> 3));
    ((vg_lite_uint32_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[1]    = 0;
    memcpy(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context) + 8, data, size);

#if gcFEATURE_VG_COMMAND_BUFFER_CACHE
    if (context->fb_command_offset + 8 + bytes > CACHE_COMMAND_BUFFER_SIZE) {
        printf("The size of cache is %d bytes, exceeding the capacity of cache buffer(%d bytes)!\n",
               context->fb_command_offset + 8 + bytes, CACHE_COMMAND_BUFFER_SIZE);
        printf("Please clear cache or increase cache buffer size!\n");
        return VG_LITE_OUT_OF_MEMORY;
    }

    if (context->backup_fb_command_flag) {
        ((uint64_t*)(context->fb_command_buffer + context->fb_command_offset))[(bytes >> 3)] = 0;
        ((vg_lite_uint32_t*)(context->fb_command_buffer + context->fb_command_offset))[0] = VG_LITE_DATA((bytes >> 3));
        ((vg_lite_uint32_t*)(context->fb_command_buffer + context->fb_command_offset))[1] = 0;
        memcpy(context->fb_command_buffer + context->fb_command_offset + 8, data, size);

        context->fb_command_offset += 8 + bytes;
    }
#endif

#if DUMP_COMMAND
    {
        vg_lite_int32_t loops;

        if (strncmp(filename, "Commandbuffer", 13)) {
            sprintf(filename, "Commandbuffer_pid%d.txt", getpid());
        }

        fp = fopen(filename, "a");

        if (fp == NULL)
            printf("error!\n");

        fprintf(fp, "Command buffer: 0x%08x, 0x%08x,\n",
                ((vg_lite_uint32_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[0], 0);
        for (loops = 0; loops < (bytes >> 3); loops++) {
            fprintf(fp, "Command buffer: 0x%08x, 0x%08x,\n",
                    ((vg_lite_uint32_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[(loops + 1) * 2],
                    ((vg_lite_uint32_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[(loops + 1) * 2 + 1]);
        }

        fclose(fp);
        fp = NULL;
    }
#endif

    CMDBUF_OFFSET(*context) += 8 + bytes;

    return VG_LITE_SUCCESS;
}

/* Push a "stall" command into the current command buffer. */
vg_lite_error_t push_stall(vg_lite_context_t* context, vg_lite_uint32_t module)
{
    vg_lite_error_t error;

    if (!has_valid_command_buffer(context))
        return VG_LITE_NO_CONTEXT;

    VG_LITE_RETURN_ERROR(HANDLE_CMD_OVERFLOW(CMDBUF_OFFSET(*context) + 16, context));

    ((vg_lite_uint32_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[0] = VG_LITE_SEMAPHORE(module);
    ((vg_lite_uint32_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[1] = 0;
    ((vg_lite_uint32_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[2] = VG_LITE_STALL(module);
    ((vg_lite_uint32_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[3] = 0;

#if gcFEATURE_VG_COMMAND_BUFFER_CACHE
    if (context->fb_command_offset + 16 > CACHE_COMMAND_BUFFER_SIZE) {
        printf("The size of cache is %d bytes, exceeding the capacity of cache buffer(%d bytes)!\n",
               context->fb_command_offset + 16, CACHE_COMMAND_BUFFER_SIZE);
        printf("Please clear cache or increase cache buffer size!\n");
        return VG_LITE_OUT_OF_MEMORY;
    }

    if (context->backup_fb_command_flag) {
        ((vg_lite_uint32_t*)(context->fb_command_buffer + context->fb_command_offset))[0] = VG_LITE_SEMAPHORE(module);
        ((vg_lite_uint32_t*)(context->fb_command_buffer + context->fb_command_offset))[1] = 0;
        ((vg_lite_uint32_t*)(context->fb_command_buffer + context->fb_command_offset))[2] = VG_LITE_STALL(module);
        ((vg_lite_uint32_t*)(context->fb_command_buffer + context->fb_command_offset))[3] = 0;

        context->fb_command_offset += 16;
    }
#endif

#if DUMP_COMMAND
    if (strncmp(filename, "Commandbuffer", 13)) {
        sprintf(filename, "Commandbuffer_pid%d.txt", getpid());
    }

    fp = fopen(filename, "a");

    if (fp == NULL)
        printf("error!\n");

    fprintf(fp, "Command buffer: 0x%08x, 0x%08x,\n",
            ((vg_lite_uint32_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[0], 0);
    fprintf(fp, "Command buffer: 0x%08x, 0x%08x,\n",
            ((vg_lite_uint32_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[2], 0);

    fclose(fp);
    fp = NULL;
#endif

    CMDBUF_OFFSET(*context) += 16;

    return VG_LITE_SUCCESS;
}

#if gcFEATURE_VG_MESH_FOR_FRAME
#if gcFEATURE_VG_SIMPLE_BLT
/* Push a "stall" command into the current command buffer (mesh variant). */
vg_lite_error_t push_mesh_stall(vg_lite_context_t* context, vg_lite_uint32_t module)
{
    vg_lite_error_t error;

    if (!has_valid_command_buffer(context))
        return VG_LITE_NO_CONTEXT;

    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x1583, 0x1F01));

    VG_LITE_RETURN_ERROR(HANDLE_CMD_OVERFLOW(CMDBUF_OFFSET(*context) + 8, context));

    ((vg_lite_uint32_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[0] = VG_LITE_STALL(module);
    ((vg_lite_uint32_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[1] = 0;

#if gcFEATURE_VG_COMMAND_BUFFER_CACHE
    if (context->fb_command_offset + 8 > CACHE_COMMAND_BUFFER_SIZE) {
        printf("The size of cache is %d bytes, exceeding the capacity of cache buffer(%d bytes)!\n",
               context->fb_command_offset + 8, CACHE_COMMAND_BUFFER_SIZE);
        printf("Please clear cache or increase cache buffer size!\n");
        return VG_LITE_OUT_OF_MEMORY;
    }

    if (context->backup_fb_command_flag) {
        ((vg_lite_uint32_t*)(context->fb_command_buffer + context->fb_command_offset))[0] = VG_LITE_STALL(module);
        ((vg_lite_uint32_t*)(context->fb_command_buffer + context->fb_command_offset))[1] = 0;

        context->fb_command_offset += 8;
    }
#endif

#if DUMP_COMMAND
    if (strncmp(filename, "Commandbuffer", 13))
        sprintf(filename, "Commandbuffer_pid%d.txt", getpid());

    fp = fopen(filename, "a");

    if (fp == NULL)
        printf("error!\n");

    fprintf(fp, "Command buffer: 0x%08x, 0x%08x,\n",
            ((vg_lite_uint32_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[0], 0);

    fclose(fp);
    fp = NULL;
#endif

    CMDBUF_OFFSET(*context) += 8;

    return VG_LITE_SUCCESS;
}
#else
vg_lite_error_t push_mesh_stall(vg_lite_context_t* context, vg_lite_uint32_t module)
{
    return VG_LITE_NOT_SUPPORT;
}
#endif /* gcFEATURE_VG_SIMPLE_BLT */
#endif /* gcFEATURE_VG_MESH_FOR_FRAME */

vg_lite_uint32_t normalize_source_blend_factor(vg_lite_uint32_t factor)
{
    return (factor == 0x0U) ? 0x1U : ((factor == 0x1U) ? 0x0U : factor);
}

vg_lite_error_t push_src_factor_state(vg_lite_uint32_t state_reg, vg_lite_uint32_t src_factor)
{
    return push_state(&s_context, state_reg, normalize_source_blend_factor(src_factor));
}

#if gcFEATURE_VG_PE_CLEAR
vg_lite_error_t push_pe_clear(vg_lite_context_t* context, vg_lite_uint32_t size)
{
    vg_lite_error_t error;

    if (!has_valid_command_buffer(context))
        return VG_LITE_NO_CONTEXT;

    VG_LITE_RETURN_ERROR(HANDLE_CMD_OVERFLOW(CMDBUF_OFFSET(*context) + 16, context));

    ((vg_lite_uint32_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[0] = VG_LITE_DATA(1);
    ((vg_lite_uint32_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[1] = 0;
    ((vg_lite_uint32_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[2] = size;
    ((vg_lite_uint32_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[3] = 0;

    CMDBUF_OFFSET(*context) += 16;

#if gcFEATURE_VG_COMMAND_BUFFER_CACHE
    if (context->fb_command_offset + 16 > CACHE_COMMAND_BUFFER_SIZE) {
        printf("The size of cache is %d bytes, exceeding the capacity of cache buffer(%d bytes)!\n",
               context->fb_command_offset + 16, CACHE_COMMAND_BUFFER_SIZE);
        printf("Please clear cache or increase cache buffer size!\n");
        return VG_LITE_OUT_OF_MEMORY;
    }

    if (context->backup_fb_command_flag) {
        ((vg_lite_uint32_t*)(context->fb_command_buffer + context->fb_command_offset))[0] = VG_LITE_DATA(1);
        ((vg_lite_uint32_t*)(context->fb_command_buffer + context->fb_command_offset))[1] = 0;
        ((vg_lite_uint32_t*)(context->fb_command_buffer + context->fb_command_offset))[2] = size;
        ((vg_lite_uint32_t*)(context->fb_command_buffer + context->fb_command_offset))[3] = 0;

        context->fb_command_offset += 16;
    }
#endif

    return VG_LITE_SUCCESS;
}
#endif

/* Push a rectangle command into the current command buffer. */
vg_lite_error_t push_rectangle(vg_lite_context_t* context, vg_lite_int32_t x, vg_lite_int32_t y, vg_lite_int32_t width,
                               vg_lite_int32_t height)
{
    vg_lite_error_t error;
    if (!has_valid_command_buffer(context))
        return VG_LITE_NO_CONTEXT;

    VG_LITE_RETURN_ERROR(HANDLE_CMD_OVERFLOW(CMDBUF_OFFSET(*context) + 16, context));

    ((vg_lite_uint32_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[0] = VG_LITE_DATA(1);
    ((vg_lite_uint32_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[1] = 0;
    ((uint16_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[4]         = (uint16_t)x;
    ((uint16_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[5]         = (uint16_t)y;
    ((uint16_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[6]         = (uint16_t)width;
    ((uint16_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[7]         = (uint16_t)height;

#if gcFEATURE_VG_COMMAND_BUFFER_CACHE
    if (context->fb_command_offset + 16 > CACHE_COMMAND_BUFFER_SIZE) {
        printf("The size of cache is %d bytes, exceeding the capacity of cache buffer(%d bytes)!\n",
               context->fb_command_offset + 16, CACHE_COMMAND_BUFFER_SIZE);
        printf("Please clear cache or increase cache buffer size!\n");
        return VG_LITE_OUT_OF_MEMORY;
    }

    if (context->backup_fb_command_flag) {
        ((vg_lite_uint32_t*)(context->fb_command_buffer + context->fb_command_offset))[0] = VG_LITE_DATA(1);
        ((vg_lite_uint32_t*)(context->fb_command_buffer + context->fb_command_offset))[1] = 0;
        ((uint16_t*)(context->fb_command_buffer + context->fb_command_offset))[4]         = (uint16_t)x;
        ((uint16_t*)(context->fb_command_buffer + context->fb_command_offset))[5]         = (uint16_t)y;
        ((uint16_t*)(context->fb_command_buffer + context->fb_command_offset))[6]         = (uint16_t)width;
        ((uint16_t*)(context->fb_command_buffer + context->fb_command_offset))[7]         = (uint16_t)height;

        context->fb_command_offset += 16;
    }
#endif

#if DUMP_COMMAND
    if (strncmp(filename, "Commandbuffer", 13)) {
        sprintf(filename, "Commandbuffer_pid%d.txt", getpid());
    }

    fp = fopen(filename, "a");

    if (fp == NULL)
        printf("error!\n");

    fprintf(fp, "Command buffer: 0x%08x, 0x%08x,\n",
            ((vg_lite_uint32_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[0], 0);

    fprintf(fp, "Command buffer: 0x%08x, 0x%08x,\n",
            ((uint16_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[5] << 16
                | ((uint16_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[4],
            ((uint16_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[7] << 16
                | ((uint16_t*)(CMDBUF_BUFFER(*context) + CMDBUF_OFFSET(*context)))[6]);

    fclose(fp);
    fp = NULL;
#endif

    CMDBUF_OFFSET(*context) += 16;

    return VG_LITE_SUCCESS;
}

vg_lite_error_t vglite_set_command_buffer(vg_lite_uint32_t physical, vg_lite_uint32_t size)
{
    vg_lite_error_t error          = VG_LITE_SUCCESS;
    void*           mapped_logical = NULL;

    if ((physical == 0) || (size == 0) || (physical % 64) || (size % 128))
        return VG_LITE_INVALID_ARGUMENT;

    if (s_context.command_buffer[0]) {
        if (submit_flag)
            VG_LITE_RETURN_ERROR(stall(&s_context, 0, (vg_lite_uint32_t)~0));

        if (!s_context.custom_cmdbuf) {
            VG_LITE_RETURN_ERROR(vglite_kernel_free(s_context.context.command_buffer[0]));
            s_context.context.command_buffer[0] = 0;

            VG_LITE_RETURN_ERROR(vglite_kernel_free(s_context.context.command_buffer[1]));
            s_context.context.command_buffer[1] = 0;
        }
        else {
            VG_LITE_RETURN_ERROR(vglite_kernel_unmap_memory(s_context.command_buffer[0],
                                                            s_context.command_buffer_size + 8));
            VG_LITE_RETURN_ERROR(vglite_kernel_unmap_memory(s_context.command_buffer[1],
                                                            s_context.command_buffer_size + 8));
        }
    }

    VG_LITE_RETURN_ERROR(vglite_kernel_map_memory(physical, size, &mapped_logical));

    s_context.context.command_buffer_logical[0]  = mapped_logical;
    s_context.context.command_buffer_physical[0] = physical;

    s_context.context.command_buffer_logical[1]  = (vg_lite_pointer)((vg_lite_uint8_t*)mapped_logical + size / 2);
    s_context.context.command_buffer_physical[1] = physical + size / 2;

    s_context.command_buffer[0]      = s_context.context.command_buffer_logical[0];
    s_context.command_buffer[1]      = s_context.context.command_buffer_logical[1];
    s_context.command_offset[0]      = 0;
    s_context.command_offset[1]      = 0;
    s_context.command_buffer_current = 0;
    /* Reserve 8 bytes in mapped command buffer so there is space for a END command. */
    s_context.command_buffer_size = (size / 2) - 8;
    s_context.custom_cmdbuf       = 1;

    return error;
}

vg_lite_error_t vglite_set_tess_buffer(vg_lite_uint32_t physical, vg_lite_uint32_t size)
{
    vg_lite_error_t error          = VG_LITE_SUCCESS;
    void*           mapped_logical = NULL;

    if ((physical == 0) || (size == 0) || (physical % 64) || (size % 64) || (size < MIN_TS_SIZE))
        return VG_LITE_INVALID_ARGUMENT;

    if (s_context.tessbuf.logical_addr) {
        if (submit_flag)
            VG_LITE_RETURN_ERROR(stall(&s_context, 0, (vg_lite_uint32_t)~0));
        if (!s_context.custom_tessbuf) {
            VG_LITE_RETURN_ERROR(vglite_kernel_free(s_context.context.tess_buffer));
            s_context.context.tess_buffer = 0;
        }
        else {
            VG_LITE_RETURN_ERROR(vglite_kernel_unmap_memory(s_context.tessbuf.logical_addr,
                                                            s_context.tessbuf.tessbuf_size
                                                                + s_context.tessbuf.countbuf_size));
        }
    }

    VG_LITE_RETURN_ERROR(vglite_kernel_map_memory(physical, size, &mapped_logical));

    s_context.tessbuf.logical_addr  = mapped_logical;
    s_context.tessbuf.physical_addr = physical;
    s_context.tessbuf.countbuf_size = size * 3 / 128;
    s_context.tessbuf.countbuf_size = VG_LITE_ALIGN(s_context.tessbuf.countbuf_size, 64);
    s_context.tessbuf.tessbuf_size  = size - s_context.tessbuf.countbuf_size;

    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A35, s_context.tessbuf.physical_addr));
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0AC8, s_context.tessbuf.tessbuf_size));
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0ACB,
                                    s_context.tessbuf.physical_addr + s_context.tessbuf.tessbuf_size));
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0ACC, s_context.tessbuf.countbuf_size));

    s_context.custom_tessbuf = 1;

    return error;
}
