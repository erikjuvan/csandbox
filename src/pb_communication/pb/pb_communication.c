// Includes
#include "pb_communication.h"
#include <stdint.h>
#include <stdbool.h>

// Constants
#define MAX_RETRY_CNT 10

// Types
typedef enum
{
    PB_COM_STATE_STARTUP,
    PB_COM_STATE_BOOT,
    PB_COM_STATE_BOOT_LOST_EL,
    PB_COM_STATE_BOOT_DRY_VER,
    PB_COM_STATE_BOOT_DRY_UPDATE,
    PB_COM_STATE_BOOT_SM_READ_SETTINGS,
    PB_COM_STATE_IDLE,
    PB_COM_STATE_POWER_ON,
    PB_COM_STATE_ACTIVE,
    PB_COM_STATE_POWER_OFF,
    PB_COM_STATE_PROD_TEST,
    PB_COM_STATE_ERROR,
    PB_COM_STATE_ANY,
} pb_com_state_t;

enum
{
    PB_COM_EVENT_INTERNAL_NEXT = PB_COM_EVENT_NUM,
    PB_COM_EVENT_INTERNAL_SKIP,
    PB_COM_EVENT_INTERNAL_STEP,
    PB_COM_EVENT_INTERNAL_RETRY,
    PB_COM_EVENT_INTERNAL_HEART,
    PB_COM_EVENT_INTERNAL_ERROR,
    PB_COM_EVENT_INTERNAL_RESET,

    PB_COM_EVENT_ALL_NUM
};

typedef void (*action_t)(void *ctx);
typedef void (*action_rsp_t)(void *data, void *ctx);

typedef struct
{
    const state_t src;
    const pb_com_event_t event;
    const state_t dst;
    const action_t action;
    const action_rsp_t action_rsp;
    const uint8_t expected_rsp_size;
    const uint8_t retry_limit;
    const char *const prefix;
    void *ctx; // optional mutable pointer to any data that action/request caller wants to relay to response
} transition_t;

typedef struct
{
    const transition_t *transitions;
    size_t count;
} state_transitions_t;

// Private function declarations
void boot_start(transition_t *t);
void error_handler(transition_t *t);
void cmd0_heart(transition_t *t);
void cmd1_dry_ver(transition_t *t);
void cmd1_dry_ver_rsp(void *data, transition_t *t);
void cmd2_dry_update(transition_t *t);
void cmd2_dry_update_step(transition_t *t);
void cmd2_dry_update_rsp(void *data, transition_t *t);
void cmd3_lost_el(transition_t *t);
void cmd3_lost_el_rsp(void *data, transition_t *t);
void cmd7_power_on(transition_t *t);
void cmd7_power_on_rsp(void *data, transition_t *t);
void cmd7_power_off(transition_t *t);
void cmd7_power_off_rsp(void *data, transition_t *t);
void cmd7_pt_enter(transition_t *t);
void cmd7_pt_enter_rsp(void *data, transition_t *t);
void cmd9_sm_read_settings(transition_t *t);
void cmd9_sm_read_settings_rsp(void *data, transition_t *t);
void cmd10_pt_heart(transition_t *t);
void cmd10_pt_heart_rsp(void *data, transition_t *t);
void cmd10_pt_start_button(transition_t *t);
void cmd10_pt_all_buttons(transition_t *t);
void cmd10_pt_get_version(transition_t *t);
void cmd10_pt_get_version_rsp(void *data, transition_t *t);

// TODO TEMP
typedef struct
{
    int x;
} lost_electricity_cmd_rsp_t;

// Private variables
static const transition_t state_startup_transitions[] = {
    {PB_COM_STATE_STARTUP,               PB_COM_EVENT_BOOT,            PB_COM_STATE_BOOT,                  boot_start,            NULL,               0,                                  0            , "BOOT START"                      },
};
static const transition_t state_boot_transitions[] = {
    {PB_COM_STATE_BOOT,                  PB_COM_EVENT_INTERNAL_NEXT,   PB_COM_STATE_BOOT_LOST_EL,          cmd3_lost_el,          cmd3_lost_el_rsp,   sizeof(lost_electricity_cmd_rsp_t), 0            , "CMD 3 (LOST EL)"                 },
};
static const transition_t state_boot_lost_el_transitions[] = {
    {PB_COM_STATE_BOOT_LOST_EL,          PB_COM_EVENT_INTERNAL_RETRY,  PB_COM_STATE_BOOT_LOST_EL,          cmd3_lost_el,          cmd3_lost_el_rsp,   sizeof(lost_electricity_cmd_rsp_t), MAX_RETRY_CNT, "CMD 3 (LOST EL)"                 },
    {PB_COM_STATE_BOOT_LOST_EL,          PB_COM_EVENT_INTERNAL_NEXT,   PB_COM_STATE_BOOT_DRY_VER,          cmd1_dry_ver,          cmd1_dry_ver_rsp,   0,                                  0            , "CMD 1 (DRY VER)"                 },
};
static const transition_t state_boot_dry_ver_transitions[] = {
    {PB_COM_STATE_BOOT_DRY_VER,          PB_COM_EVENT_INTERNAL_RETRY,  PB_COM_STATE_BOOT_DRY_VER,          cmd1_dry_ver,          cmd1_dry_ver_rsp,   0,                                  MAX_RETRY_CNT, "CMD 1 (DRY VER)"                 },
    {PB_COM_STATE_BOOT_DRY_VER,          PB_COM_EVENT_INTERNAL_NEXT,   PB_COM_STATE_BOOT_DRY_UPDATE,       cmd2_dry_update,       cmd2_dry_update_rsp,0,                                  0            , "CMD 2 (DRY UPDATE)"              },
    {PB_COM_STATE_BOOT_DRY_VER,          PB_COM_EVENT_INTERNAL_SKIP,   PB_COM_STATE_BOOT_SM_READ_SETTINGS, cmd9_sm_read_settings,                                                         0            , "CMD 9 (SM - READ SETT)"          },
};
static const transition_t state_boot_dry_update_transitions[] = {
    {PB_COM_STATE_BOOT_DRY_UPDATE,       PB_COM_EVENT_INTERNAL_RETRY,  PB_COM_STATE_BOOT_DRY_UPDATE,       cmd2_dry_update,                                                               MAX_RETRY_CNT, "CMD 2 (DRY UPDATE)"              },
    {PB_COM_STATE_BOOT_DRY_UPDATE,       PB_COM_EVENT_INTERNAL_STEP,   PB_COM_STATE_BOOT_DRY_UPDATE,       cmd2_dry_update_step,                                                          0            , "CMD 2 (DRY UPDATE)"              },
    {PB_COM_STATE_BOOT_DRY_UPDATE,       PB_COM_EVENT_INTERNAL_NEXT,   PB_COM_STATE_BOOT_SM_READ_SETTINGS, cmd9_sm_read_settings,                                                         0            , "CMD 9 (SM - READ SETT)"          },
};
static const transition_t state_boot_sm_read_settings_transitions[] = {
    {PB_COM_STATE_BOOT_SM_READ_SETTINGS, PB_COM_EVENT_INTERNAL_RETRY,  PB_COM_STATE_BOOT_SM_READ_SETTINGS, cmd9_sm_read_settings,                                                         MAX_RETRY_CNT, "CMD 9 (SM - READ SETT)"          },
    {PB_COM_STATE_BOOT_SM_READ_SETTINGS, PB_COM_EVENT_INTERNAL_NEXT,   PB_COM_STATE_IDLE,                  NULL,                                                                          0            , ""                                },
};
static const transition_t state_idle_transitions[] = {
    {PB_COM_STATE_IDLE,                  PB_COM_EVENT_POWER_ON,        PB_COM_STATE_POWER_ON,              cmd7_power_on,         cmd7_power_on_rsp,  0,                                  0            , "CMD 7 (CHANGE STATUS: POWER ON)" },
    {PB_COM_STATE_IDLE,                  PB_COM_EVENT_PT_ENTER,        PB_COM_STATE_PROD_TEST,             cmd7_pt_enter,         cmd7_pt_enter_rsp,  0,                                  0            , "CMD 7 (CHANGE STATUS: PROD TEST)"},
};
static const transition_t state_power_on_transitions[] = {
    {PB_COM_STATE_POWER_ON,              PB_COM_EVENT_INTERNAL_RETRY,  PB_COM_STATE_POWER_ON,              cmd7_power_on,         cmd7_power_on_rsp,  0,                                  MAX_RETRY_CNT, "CMD 7 (CHANGE STATUS: POWER ON)" },
    {PB_COM_STATE_POWER_ON,              PB_COM_EVENT_INTERNAL_NEXT,   PB_COM_STATE_ACTIVE,                NULL,                                                                          0            , ""                                },
};
static const transition_t state_active_transitions[] = {
    {PB_COM_STATE_ACTIVE,                PB_COM_EVENT_INTERNAL_HEART,  PB_COM_STATE_ACTIVE,                cmd0_heart,                                                                    0            , "CMD 0 (HEART)"                   },
    {PB_COM_STATE_ACTIVE,                PB_COM_EVENT_POWER_OFF,       PB_COM_STATE_POWER_OFF,             cmd7_power_off,        cmd7_power_off_rsp, 0,                                  0            , "CMD 7 (CHANGE STATUS: POWER OFF)"},
};
static const transition_t state_power_off_transitions[] = {
    {PB_COM_STATE_POWER_OFF,             PB_COM_EVENT_INTERNAL_RETRY,  PB_COM_STATE_POWER_OFF,             cmd7_power_off,        cmd7_power_off_rsp, 0,                                  MAX_RETRY_CNT, "CMD 7 (CHANGE STATUS: POWER OFF)"},
    {PB_COM_STATE_POWER_OFF,             PB_COM_EVENT_INTERNAL_NEXT,   PB_COM_STATE_IDLE,                  NULL,                  NULL,               0,                                  0            , ""                                },
};
static const transition_t state_prod_test_transitions[] = {
    {PB_COM_STATE_PROD_TEST,             PB_COM_EVENT_INTERNAL_HEART,  PB_COM_STATE_PROD_TEST,             cmd10_pt_heart,        cmd10_pt_heart_rsp, sizeof(pt_heart),                   0            , "CMD 10 (PROD TEST HEART)"        },
    {PB_COM_STATE_PROD_TEST,             PB_COM_EVENT_PT_START_BUTTON, PB_COM_STATE_PROD_TEST,             cmd10_pt_start_button,                                                         0            , "CMD 10 (PROD TEST START BUTTON)" },
    {PB_COM_STATE_PROD_TEST,             PB_COM_EVENT_PT_ALL_BUTTONS,  PB_COM_STATE_PROD_TEST,             cmd10_pt_all_buttons,                                                          0            , "CMD 10 (PROD TEST ALL BUTTONS)"  },
    {PB_COM_STATE_PROD_TEST,             PB_COM_EVENT_PT_GET_VERSION,  PB_COM_STATE_PROD_TEST,             cmd10_pt_get_version,                                                          0            , "CMD 10 (PROD TEST GET VERSION)"  },
};
static const transition_t state_error_transitions[] = {
    {PB_COM_STATE_ERROR,                 PB_COM_EVENT_INTERNAL_RESET,  PB_COM_STATE_BOOT,                  boot_start,            NULL,               0,                                  0            , "BOOT AFTER ERROR"                }, // Must be last so events with defined events can consume the event
};
static const transition_t state_any_transitions[] = {
    {PB_COM_STATE_ANY,                   PB_COM_EVENT_INTERNAL_ERROR,  PB_COM_STATE_ERROR,                 error_handler,         NULL,               0,                                  0            , "ERROR"                           }, // Must be last so events with defined events can consume the event
};

static const state_transitions_t transition_map[] = {
    [PB_COM_STATE_STARTUP]               = { state_startup_transitions,               ARRAY_SIZE(state_startup_transitions) },
    [PB_COM_STATE_BOOT]                  = { state_boot_transitions,                  ARRAY_SIZE(state_boot_transitions) },
    [PB_COM_STATE_BOOT_LOST_EL]          = { state_boot_lost_el_transitions,          ARRAY_SIZE(state_boot_lost_el_transitions) },
    [PB_COM_STATE_BOOT_DRY_VER]          = { state_boot_dry_ver_transitions,          ARRAY_SIZE(state_boot_dry_ver_transitions) },
    [PB_COM_STATE_BOOT_DRY_UPDATE]       = { state_boot_dry_update_transitions,       ARRAY_SIZE(state_boot_dry_update_transitions) },
    [PB_COM_STATE_BOOT_SM_READ_SETTINGS] = { state_boot_sm_read_settings_transitions, ARRAY_SIZE(state_boot_sm_read_settings_transitions) },
    [PB_COM_STATE_IDLE]                  = { state_idle_transitions,                  ARRAY_SIZE(state_idle_transitions) },
    [PB_COM_STATE_POWER_ON]              = { state_power_on_transitions,              ARRAY_SIZE(state_power_on_transitions) },
    [PB_COM_STATE_ACTIVE]                = { state_active_transitions,                ARRAY_SIZE(state_active_transitions) },
    [PB_COM_STATE_POWER_OFF]             = { state_power_off_transitions,             ARRAY_SIZE(state_power_off_transitions) },
    [PB_COM_STATE_PROD_TEST]             = { state_prod_test_transitions,             ARRAY_SIZE(state_prod_test_transitions) },
    [PB_COM_STATE_ERROR]                 = { state_error_transitions,                 ARRAY_SIZE(state_error_transitions) },
    [PB_COM_STATE_ANY]                   = { state_any_transitions,                   ARRAY_SIZE(state_any_transitions) },
};

static transition_t transition_table[] = {                                                                                                                                             // ↱(only check if EVENT_INTERNAL_RETRY, 0 - UNLIMITED)
  // src,                                event,                        dst,                                action,                action_rsp,         expected_rsp_size,                  retry_limit,   prefix
    {PB_COM_STATE_STARTUP,               PB_COM_EVENT_BOOT,            PB_COM_STATE_BOOT,                  boot_start,            NULL,               0,                                  0            , "BOOT START"                      },
    {PB_COM_STATE_BOOT,                  PB_COM_EVENT_INTERNAL_NEXT,   PB_COM_STATE_BOOT_LOST_EL,          cmd3_lost_el,          cmd3_lost_el_rsp,   sizeof(lost_electricity_cmd_rsp_t), 0            , "CMD 3 (LOST EL)"                 },
    {PB_COM_STATE_BOOT_LOST_EL,          PB_COM_EVENT_INTERNAL_RETRY,  PB_COM_STATE_BOOT_LOST_EL,          cmd3_lost_el,          cmd3_lost_el_rsp,   sizeof(lost_electricity_cmd_rsp_t), MAX_RETRY_CNT, "CMD 3 (LOST EL)"                 },
    {PB_COM_STATE_BOOT_LOST_EL,          PB_COM_EVENT_INTERNAL_NEXT,   PB_COM_STATE_BOOT_DRY_VER,          cmd1_dry_ver,          cmd1_dry_ver_rsp,                                       0            , "CMD 1 (DRY VER)"                 },
    {PB_COM_STATE_BOOT_DRY_VER,          PB_COM_EVENT_INTERNAL_RETRY,  PB_COM_STATE_BOOT_DRY_VER,          cmd1_dry_ver,          cmd1_dry_ver_rsp,                                       MAX_RETRY_CNT, "CMD 1 (DRY VER)"                 },
    {PB_COM_STATE_BOOT_DRY_VER,          PB_COM_EVENT_INTERNAL_NEXT,   PB_COM_STATE_BOOT_DRY_UPDATE,       cmd2_dry_update,                                                               0            , "CMD 2 (DRY UPDATE)"              },
    {PB_COM_STATE_BOOT_DRY_VER,          PB_COM_EVENT_INTERNAL_SKIP,   PB_COM_STATE_BOOT_SM_READ_SETTINGS, cmd9_sm_read_settings,                                                         0            , "CMD 9 (SM - READ SETT)"          },
    {PB_COM_STATE_BOOT_DRY_UPDATE,       PB_COM_EVENT_INTERNAL_RETRY,  PB_COM_STATE_BOOT_DRY_UPDATE,       cmd2_dry_update,                                                               MAX_RETRY_CNT, "CMD 2 (DRY UPDATE)"              },
    {PB_COM_STATE_BOOT_DRY_UPDATE,       PB_COM_EVENT_INTERNAL_STEP,   PB_COM_STATE_BOOT_DRY_UPDATE,       cmd2_dry_update_step,                                                          0            , "CMD 2 (DRY UPDATE)"              },
    {PB_COM_STATE_BOOT_DRY_UPDATE,       PB_COM_EVENT_INTERNAL_NEXT,   PB_COM_STATE_BOOT_SM_READ_SETTINGS, cmd9_sm_read_settings,                                                         0            , "CMD 9 (SM - READ SETT)"          },
    {PB_COM_STATE_BOOT_SM_READ_SETTINGS, PB_COM_EVENT_INTERNAL_RETRY,  PB_COM_STATE_BOOT_SM_READ_SETTINGS, cmd9_sm_read_settings,                                                         MAX_RETRY_CNT, "CMD 9 (SM - READ SETT)"          },
    {PB_COM_STATE_BOOT_SM_READ_SETTINGS, PB_COM_EVENT_INTERNAL_NEXT,   PB_COM_STATE_IDLE,                  NULL,                                                                          0            , ""                                },
    {PB_COM_STATE_IDLE,                  PB_COM_EVENT_POWER_ON,        PB_COM_STATE_POWER_ON,              cmd7_power_on,         cmd7_power_on_rsp,  0,                                  0            , "CMD 7 (CHANGE STATUS: POWER ON)" },
    {PB_COM_STATE_IDLE,                  PB_COM_EVENT_PT_ENTER,        PB_COM_STATE_PROD_TEST,             cmd7_pt_enter,         cmd7_pt_enter_rsp,  0,                                  0            , "CMD 7 (CHANGE STATUS: PROD TEST)"},
    {PB_COM_STATE_POWER_ON,              PB_COM_EVENT_INTERNAL_RETRY,  PB_COM_STATE_POWER_ON,              cmd7_power_on,         cmd7_power_on_rsp,  0,                                  MAX_RETRY_CNT, "CMD 7 (CHANGE STATUS: POWER ON)" },
    {PB_COM_STATE_POWER_ON,              PB_COM_EVENT_INTERNAL_NEXT,   PB_COM_STATE_ACTIVE,                NULL,                                                                          0            , ""                                },
    {PB_COM_STATE_ACTIVE,                PB_COM_EVENT_INTERNAL_HEART,  PB_COM_STATE_ACTIVE,                cmd0_heart,                                                                    0            , "CMD 0 (HEART)"                   },
    {PB_COM_STATE_ACTIVE,                PB_COM_EVENT_POWER_OFF,       PB_COM_STATE_POWER_OFF,             cmd7_power_off,        cmd7_power_off_rsp, 0,                                  0            , "CMD 7 (CHANGE STATUS: POWER OFF)"},
    {PB_COM_STATE_POWER_OFF,             PB_COM_EVENT_INTERNAL_RETRY,  PB_COM_STATE_POWER_OFF,             cmd7_power_off,        cmd7_power_off_rsp, 0,                                  MAX_RETRY_CNT, "CMD 7 (CHANGE STATUS: POWER OFF)"},
    {PB_COM_STATE_POWER_OFF,             PB_COM_EVENT_INTERNAL_NEXT,   PB_COM_STATE_IDLE,                  NULL,                                                                          0            , ""                                },
    {PB_COM_STATE_PROD_TEST,             PB_COM_EVENT_INTERNAL_HEART,  PB_COM_STATE_PROD_TEST,             cmd10_pt_heart,                                                                0            , "CMD 10 (PROD TEST HEART)"        },
    {PB_COM_STATE_PROD_TEST,             PB_COM_EVENT_PT_START_BUTTON, PB_COM_STATE_PROD_TEST,             cmd10_pt_start_button,                                                         0            , "CMD 10 (PROD TEST START BUTTON)" },
    {PB_COM_STATE_PROD_TEST,             PB_COM_EVENT_PT_ALL_BUTTONS,  PB_COM_STATE_PROD_TEST,             cmd10_pt_all_buttons,                                                          0            , "CMD 10 (PROD TEST ALL BUTTONS)"  },
    {PB_COM_STATE_PROD_TEST,             PB_COM_EVENT_PT_GET_VERSION,  PB_COM_STATE_PROD_TEST,             cmd10_pt_get_version,                                                          0            , "CMD 10 (PROD TEST GET VERSION)"  },
    {PB_COM_STATE_ERROR,                 PB_COM_EVENT_INTERNAL_RESET,  PB_COM_STATE_BOOT,                  boot_start,            NULL,               0,                                  0            , "BOOT AFTER ERROR"                }, // Must be last so events with defined events can consume the event
    {PB_COM_STATE_ANY,                   PB_COM_EVENT_INTERNAL_ERROR,  PB_COM_STATE_ERROR,                 error_handler,         NULL,               0,                                  0            , "ERROR"                           }, // Must be last so events with defined events can consume the event
};

// TODO TEMP
struct
{
    struct
    {
        pb_com_state_t state;
        uint8_t retry_cnt;
        uint32_t active_time_ms;
    } fsm;

} pb_com;

// Global Functions
void PB_Communication_Init(void)
{

}

void PB_Communication_Process(void)
{
    pb_com_event_t event = event_queue_pop();
    if (event == PB_COM_EVENT_NONE) {
        return;
    }

    const state_transitions_t *ts = &transition_map[pb_com.fsm.state];
    for (size_t i = 0; i < ts->count; ++i) {
        const transition_t *t = &ts->transitions[i];
        if (t->event == event) {
            handle_transition(t);
            return;
        }
    }

    // fallback for STATE_ANY
    ts = &transition_map[PB_COM_STATE_ANY];
    for (size_t i = 0; i < ts->count; ++i) {
        if (ts->transitions[i].event == event) {
            handle_transition(&ts->transitions[i]);
            return;
        }
    }

    TRACE_WAR("Ignoring event:%s in state:%s", event_to_text(event), state_to_text(pb_com.fsm.state));
}

void PB_Communication_Post_Event(pb_com_event_t event) // global - can only call global events
{
    if (event >= PB_COM_EVENT_NONE && event < PB_COM_EVENT_NUM) {
        post_event_any(event);
    } else {
        TRACE_WAR("Attempt to post internal or invalid event: %s", event_to_text(event));
    }
}

void PB_Communication_Tick_ISR(void)
{
    pb_com.fsm.active_time_ms++;

    if (pb_com.fsm.active_time_ms > 150) {
        pb_com.fsm.active_time_ms = 0;
        post_event(PB_COM_EVENT_INTERNAL_HEART);
    }
}

static void handle_transition(transition_t *t)
{
    TRACE_DEB("%s%s -- %s --> {%s}", state_to_text(pb_com.fsm.state), t->src == PB_COM_STATE_ANY ? "(ANY)" : "",
         event_to_text(t->event), state_to_text(t->dst)); // Note we use data.state instead of transition.state since that could be STATE_ANY

    // Check if transitioning to a new state
    if (pb_com.fsm.state != t->dst) {
        pb_com.fsm.state = t->dst;
        pb_com.fsm.retry_cnt = 0;
    }

    // Check for max retries
    if (t->event != PB_COM_EVENT_INTERNAL_RETRY) {
        pb_com.fsm.retry_cnt = 0;
    } else {
        pb_com.fsm.retry_cnt++;
        if (t->retry_limit > 0 && pb_com.fsm.retry_cnt > t->retry_limit) {
            post_event(PB_COM_EVENT_INTERNAL_ERROR);
            return;
        }
    }

    if (t->action != NULL)
    {
        t->action(t);
    }
}

static void post_event_any(pb_com_event_t event) // local - can call any event (global + internal)
{
    if (event > PB_COM_EVENT_NONE && event < PB_COM_EVENT_ALL_NUM) {
        if (event_queue_push(event) == false) {
            TRACE_ERR("Event queue full! Discarding event: %s", event_to_text(event));
        }
    } else {
        TRACE_WAR("Invalid event: %s", event_to_text(event));
    }
}

#define PB_REQ_CMD0_HEARTBEAT(data, size, t) req_send_and_verify(COM_GPB_CMD_HEARTBEAT,        COM_GPB_SUBCMD_NONE, data, size, t)
#define PB_REQ_CMD3_LOST_EL(data, size, t)   req_send_and_verify(COM_GPB_CMD_LOST_ELECTRICITY, COM_GPB_SUBCMD_NONE, data, size, t)

bool req_send_and_verify(uint8_t cmd, uint8_t subcmd, void *data, uint8_t size, transition_t *t)
{
    bool ret = COM_PB_SendRequest(cmd, subcmd, data, size, _common_rsp_callback, t);

    if (ret == false) {
        TRACE_ERR("%s (REQ) - Queue full", t->prefix);
    } else {
        TRACE_DEB("%s (REQ) - Sent", t->prefix);
        // pb_com.req_cnt++; // TODO
    }

    return ret;
}


bool rsp_verify(ccp_rsp_t *rsp, transition_t *t)
{
    if (rsp == NULL) {
        return false;
    }
    if (rsp->status != CCP_STATUS_OK) {
        return false;
    }
    if (rsp->data == NULL) {
        return false;
    }
    if (rsp->data_len < t->expected_rsp_size) {
        return false;
    }

    refresh_error_timer();

    TRACE_DEB("%d (RSP) - OK", t->prefix);

    return true;
}

void _common_rsp_callback(uint8_t port, ccp_rsp_t *rsp)
{
    // pb_com.rsp_cnt++; // TODO
    transition_t *t = (transition_t*) rsp->ctx;
    if (rsp_verify(rsp, t) == false) {
        post_event(PB_COM_EVENT_INTERNAL_RETRY);
        return;
    }

    if (t->rsp_cb != NULL) {
        t->rsp_cb(rsp->data, t);
    }
}

void boot_start(transition_t *t)
{
    TRACE_DEB("%s OK", t->prefix);
    post_event(PB_COM_EVENT_INTERNAL_NEXT);
}

void cmd0_heart(transition_t *t)
{
    // Prep data
    _fill_hb();
    PB_REQ_CMD0_HEARTBEAT(data.heart.req, sizeof(data.heart.req), t); // if false ISR will trigger a new heartbeat request, so don't worry
    _clear_hb();
}

void cmd0_heart_rsp(void *data, transition_t *t)
{
    heartbeat_data_cmd_rsp_t* hb = (heartbeat_data_cmd_rsp_t*)data;
    TRACE_DEB("%s ID:%d, ...", t->prefix, hb->prog_id);
}

void cmd1_dry_ver(transition_t *t)
{
    if (PB_REQ_CMD1_DRY_VER(NULL, 0, t) == false) {
        post_event(PB_COM_EVENT_INTERNAL_RETRY);
    }
}

void cmd1_dry_ver_rsp(void *data, transition_t *t)
{
    data.dt_ver.rsp = (drytable_ver_cmd_rsp_t*)data;
    if (gvar.ver != data.dt_ver.rsp.ver)
        post_event(PB_COM_EVENT_INTERNAL_NEXT);
    else
        if dt_layout_init()
            post_event(PB_COM_EVENT_INTERNAL_SKIP);
        else
            post_event(PB_COM_EVENT_INTERNAL_NEXT);
}

void cmd2_dry_update(transition_t *t)
{
    data.dt_update.req.curr_pkg_num = 0
    TRACE_DEB("%s Started", t->prefix)
    if PB_REQ_CMD2_DRY_UPDATE(&data.dt_update.req, sizeof(data.dt_update.req), t) == false
        post_event(PB_COM_EVENT_INTERNAL_RETRY)
}

void cmd2_dry_update_step(transition_t *t)
{
    data.dt_update.req.curr_pkg_num++
    if PB_REQ_CMD2_DRY_UPDATE(&data.dt_update.req, sizeof(data.dt_update.req), t) == false
        post_event(PB_COM_EVENT_INTERNAL_RETRY)
}

void cmd2_dry_update_rsp(void *data, transition_t *t)
{
    data.dt_update.rsp = (drytable_update_cmd_rsp_t)data
    if data.dt_update.rsp.pkt_num < total_pkts
        TRACE_DEB("%s Progress %d/%d", t->prefix, pkt_num, total_pkts)
        post_event(PB_COM_EVENT_INTERNAL_STEP)
    else if data.dt_update.rsp.pkt_num == total_pkts
        TRACE_DEB("%s Done", t->prefix)
        post_event(PB_COM_EVENT_INTERNAL_NEXT)
    else
        post_event(PB_COM_EVENT_INTERNAL_ERROR)
}

void cmd3_lost_el(transition_t *t)
{
    if PB_REQ_CMD3_LOST_EL(NULL, 0, t) == false
        post_event(PB_COM_EVENT_INTERNAL_RETRY)
}

void cmd3_lost_el_rsp(void *data, transition_t *t)
{
    data.lost_el.rsp = (lost_electricity_cmd_rsp_t)data
    post_event(PB_COM_EVENT_INTERNAL_NEXT)
}
