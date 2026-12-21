/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#include "debug_mailbox.h"
#include "demo.h"
#include "ch32x035.h"
#include "app.h"
#include "PIOC_SFR.h"
#include "extended.h"
#include "iic_monitor.h"
#include "ui.h"
#include "dshot_rx.h"
#include "measurement.h"
#include "charge_bench.h"
volatile debug_mailbox_t g_debug_mailbox;
volatile uint32_t g_debug_io_test,g_debug_io_result[8];
volatile uint32_t g_debug_ui_benchmark,g_debug_ui_result[5];
volatile uint32_t g_debug_dshot_test,g_debug_dshot_result[24];
volatile uint8_t g_debug_dshot_status[64];
volatile uint8_t g_debug_measurement_status[64];
#if FEATURE_POWER
volatile uint8_t g_debug_charge_status[64];
#endif
void debug_mailbox_poll(void){
    charge_bench_poll(milliseconds);
    static uint32_t next;
    static uint8_t benchmark_stage;
    static uint32_t benchmark_due,benchmark_ms,benchmark_cpu,benchmark_frames;
    if(g_debug_ui_benchmark==1&&!benchmark_stage){
        benchmark_stage=1;benchmark_due=milliseconds+1000u;
    }
    if(benchmark_stage&&(int32_t)(milliseconds-benchmark_due)>=0){
        if(benchmark_stage==1){
            app_external_mode(MODE_SAFE);
            benchmark_ms=milliseconds;benchmark_cpu=ui_cpu_us_total;benchmark_frames=ui_frames;ui_row_us_max=0;
        }else if(benchmark_stage<=10)app_event(3);
        else{
            g_debug_ui_result[0]=milliseconds-benchmark_ms;
            g_debug_ui_result[1]=ui_cpu_us_total-benchmark_cpu;
            g_debug_ui_result[2]=ui_frames-benchmark_frames;
            g_debug_ui_result[3]=ui_row_us_max;
            g_debug_ui_result[4]=stack_used();
            g_debug_ui_benchmark=0;benchmark_stage=0;
        }
        if(benchmark_stage){++benchmark_stage;benchmark_due=milliseconds+400u;}
    }
    if(g_debug_mailbox.sequence!=g_debug_mailbox.done){
        app_event((uint8_t)g_debug_mailbox.event);
        g_debug_mailbox.done=g_debug_mailbox.sequence;
    }
    if((int32_t)(milliseconds-next)>=0){
        uint8_t data[64]={0};app_diagnostics(data);
        for(unsigned i=0;i<64;i++)g_debug_mailbox.snapshot[i]=data[i];
        memset(data,0,sizeof(data));dshot_status(data);
        for(unsigned i=0;i<64;i++)g_debug_dshot_status[i]=data[i];
        measurement_diagnostics(data);
        for(unsigned i=0;i<64;i++)g_debug_measurement_status[i]=data[i];
#if FEATURE_POWER
        charge_diagnostics(data);
        for(unsigned i=0;i<64;i++)g_debug_charge_status[i]=data[i];
#endif
        next=milliseconds+50u;
    }
}
