#include <trx/game/fx/common.h>

#include <trx/config.h>
#include <trx/core/json/util/read_io.h>
#include <trx/core/json/util/write_io.h>
#include <trx/debug.h>

#include <stdint.h>

#define M_MAX_MODULES 16

static const FX_MODULE *m_Modules[M_MAX_MODULES];
static int32_t m_ModuleCount = 0;

void FX_RegisterModule(const FX_MODULE *const module)
{
    ASSERT(m_ModuleCount < M_MAX_MODULES);
    m_Modules[m_ModuleCount++] = module;
}

void FX_NewFrame(void)
{
    for (int32_t i = 0; i < m_ModuleCount; i++) {
        if (m_Modules[i]->new_frame_func != nullptr) {
            m_Modules[i]->new_frame_func();
        }
    }
}

#if defined(__DREAMCAST__)
    #include <stddef.h>
// In assembly (creature_sh4.S, dc_call_each). TRX_DC_ASMOFF4 bit 8 turns it
// off.
extern uint32_t g_DC_AsmOff4;
extern void dc_call_each(const void *const *list, int32_t count, int32_t off);
#endif

void FX_Control(void)
{
#if defined(__DREAMCAST__)
    if ((g_DC_AsmOff4 & 8) == 0) {
        dc_call_each(
            (const void *const *)m_Modules, m_ModuleCount,
            offsetof(FX_MODULE, control_func));
        return;
    }
#endif
    for (int32_t i = 0; i < m_ModuleCount; i++) {
        if (m_Modules[i]->control_func != nullptr) {
            m_Modules[i]->control_func();
        }
    }
}

void FX_Draw(void)
{
#if defined(__DREAMCAST__)
    if ((g_DC_AsmOff4 & 8) == 0) {
        dc_call_each(
            (const void *const *)m_Modules, m_ModuleCount,
            offsetof(FX_MODULE, draw_func));
        return;
    }
#endif
    for (int32_t i = 0; i < m_ModuleCount; i++) {
        if (m_Modules[i]->draw_func != nullptr) {
            m_Modules[i]->draw_func();
        }
    }
}

void FX_Reset(void)
{
    for (int32_t i = 0; i < m_ModuleCount; i++) {
        if (m_Modules[i]->reset_func != nullptr) {
            m_Modules[i]->reset_func();
        }
    }
}

void FX_Save(JSON_WRITE_IO *const io)
{
    if (!g_Config.gameplay.enable_enhanced_saves) {
        return;
    }

    for (int32_t i = 0; i < m_ModuleCount; i++) {
        const FX_MODULE *const module = m_Modules[i];
        if (module->save_func == nullptr) {
            continue;
        }
        JSONW_PUSH_OBJECT(io);
        module->save_func(io);
        JSONW_POP_AND_SET_NZ(io, module->save_key);
    }
}

RESULT FX_Load(JSON_READ_IO *const io)
{
    const bool enabled = g_Config.gameplay.enable_enhanced_saves;
    for (int32_t i = 0; i < m_ModuleCount; i++) {
        const FX_MODULE *const module = m_Modules[i];
        if (module->load_func == nullptr) {
            continue;
        }
        if (module->reset_func != nullptr) {
            module->reset_func();
        }
        if (!enabled || !JSON_ReadIO_HasKey(io, module->save_key)) {
            continue;
        }
        MUST(JSON_PUSH(io, module->save_key));
        MUST(module->load_func(io));
        MUST(JSON_POP(io));
    }
    return OK;
}
