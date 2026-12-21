/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#include "ui_content.h"
#include "feature_registry.h"
#include "ui_theme.h"
#include "feature_config.h"
#include "protocol_api.h"
#include <string.h>
/* Single-language builds preprocess away the unused copy. */
#define UI_PAIR(zh,en) (zh)
#define UI_PICK(s) (s)
#define UI_COPY(zh,en) (zh)
static const char *name(uint8_t id,bool eva){(void)eva;switch(id){
#if FEATURE_POWER
#if FEATURE_POWER
 case APP_MENU_POWER:return UI_COPY("电源","POWER");
#else
 case APP_MENU_POWER:return UI_COPY("电压诱骗","EXTERNAL POWER");
#endif
#endif
#if FEATURE_SCAN
 case APP_MENU_SCAN:return UI_COPY("协议扫描","PROTOCOL SCAN");
#endif
 default:return UI_COPY("设置","SYSTEM CONFIG");}}
static void num(char *s,uint32_t v){char b[11];unsigned n=0,p=0;do{b[n++]='0'+v%10;v/=10;}while(v);while(n)s[p++]=b[--n];s[p]=0;}
static void unit(char *s,uint32_t v,const char *suffix){num(s,v);strcat(s,suffix);}
static void __attribute__((unused)) fixed(char *s,uint16_t v,char suffix){num(s,v/1000);unsigned n=strlen(s);s[n++]='.';s[n++]='0'+v/100%10;s[n++]='0'+v/10%10;if(suffix!='V')s[n++]='0'+v%10;s[n++]=suffix=='v'?'V':suffix;s[n]=0;}
static void row(ui_content_t *c,const char *label,const char *value){unsigned n=c->count++;strcpy(c->label[n],label);strcpy(c->value[n],value);}
void ui_content_build(const app_view_t *v,ui_content_t *c){
 bool eva=v->theme==UI_EVA01||v->theme==UI_EVA02;(void)eva;
 memset(c,0,sizeof(*c));c->title=name(v->menu_index,eva);c->subtitle="ANILINK";c->hint=UI_COPY("双键确认 长按返回","BOTH:OK HOLD:BACK");
 c->menu_id=v->menu_index;c->position=feature_menu_position(v->menu_index)+1;c->total=feature_menu_count();c->selected=255;
 if(v->screen==APP_SCREEN_MENU){c->menu=1;c->hint=UI_COPY("双键确认 长按返回","L/R:SELECT BOTH:ENTER");return;}
 char a[32],b[32];(void)b;
 switch(v->screen){
#if FEATURE_POWER
 case APP_SCREEN_SUPPLY:
  c->settings=1;c->selected=0;c->editing=1;
  c->position=v->power_field+1;c->total=2;c->subtitle=UI_COPY("模式","MODE");
  row(c,c->subtitle,v->power_field?UI_COPY("电池充电","BATTERY CHARGE"):UI_COPY("电压输出","VOLTAGE OUTPUT"));
  c->hint=UI_COPY("左右选 双键进入","L/R:SELECT BOTH:ENTER");break;
#endif

#if FEATURE_POWER
 case APP_SCREEN_POWER:
  c->power=v->power_running;c->subtitle=v->power_protocol?"PPS":"PD";c->selected=0;c->editing=1;
  fixed(a,v->requested_mv,'V');row(c,UI_COPY("目标电压","SET V"),a);
  if(v->power_running){
   fixed(a,v->requested_ma,'A');row(c,UI_COPY("电流上限","LIMIT I"),a);
   fixed(a,v->measured_mv,'V');fixed(b,v->measured_ma,'A');
   row(c,UI_COPY("实测电压","ACT V"),v->voltage_valid?a:"--.--V");
   row(c,UI_COPY("实测电流","ACT I"),v->current_valid?b:"-.--A");
   c->hint=v->output_enabled?UI_COPY("左右调压 双键停止","L/R:V BOTH:STOP"):UI_COPY("协商中 长按停止","NEGOTIATING HOLD:STOP");
  }else c->hint=v->power_available?(v->power_field==3?UI_COPY("双键开始 长按退出","BOTH:START HOLD:EXIT"):UI_COPY("左右调 双键确认","L/R:ADJUST BOTH:OK")):UI_COPY("未读取匹配能力","NO MATCHING CAPABILITY");
  break;
#endif
#if FEATURE_SCAN
 case APP_SCREEN_SCAN:
  row(c,"PD",v->scan_running?UI_COPY("正在扫描","SCANNING"):v->scan_done?(v->scan_has_pd?(v->scan_revision>=2?"PD 3.x":"PD 2.0"):UI_COPY("未检测到PD","NO PD")):UI_COPY("双键开始","BOTH:START"));row(c,"PPS",v->scan_has_pps?UI_COPY("支持","SUPPORTED"):UI_COPY("未检测","NOT FOUND"));num(a,v->scan_count);row(c,UI_COPY("能力","CAPS"),a);break;
#endif
#if FEATURE_POWER
 case APP_SCREEN_BATTERY:{
  const charge_status_t *s=&v->charge;c->title=UI_COPY("电池充电","ENERGY TRANSFER");
  static const char *const phases[]={UI_PAIR("已停止","STOPPED"),UI_PAIR("匹配PPS电压","MATCHING PPS VOLTAGE"),UI_PAIR("比较PD与BAT","COMPARING PD / BAT"),UI_PAIR("采集电流","SAMPLING CURRENT"),UI_PAIR("限流充电中","CURRENT-LIMIT CHARGE"),UI_PAIR("正在连续调压","REGULATING VOLTAGE"),UI_PAIR("等待电流稳定","WAIT CURRENT SETTLE"),UI_PAIR("关断重新比较","OUTPUT OFF / RECHECK"),UI_PAIR("达到截止电压","CUTOFF REACHED"),UI_PAIR("充电已停止","CHARGE STOPPED")};
  static const char *const errors[]={"",UI_PAIR("参数无效","INVALID PARAMETERS"),UI_PAIR("采样异常","SAMPLE ERROR"),UI_PAIR("电压不符串数","CELL VOLTAGE MISMATCH"),UI_PAIR("达到截止电压","CUTOFF REACHED"),UI_PAIR("PPS能力不足","INSUFFICIENT PPS"),UI_PAIR("PD连接异常","PD CONNECTION ERROR"),UI_PAIR("电压匹配超时","VOLTAGE MATCH TIMEOUT"),UI_PAIR("过流已关断","OVERCURRENT / OFF"),UI_PAIR("压差反向关断","REVERSE DELTA / OFF"),UI_PAIR("电流异常","CURRENT ERROR"),UI_PAIR("等待PPS就绪","WAIT PPS READY"),
    UI_PAIR("请先校准电压电流","CALIBRATE V + I"),
    UI_PAIR("需100W 5A PPS","100W + 5A PPS ONLY"),
    UI_PAIR("电流零点异常","ZERO ERROR"),UI_PAIR("测试时间到","TIME LIMIT"),
    UI_PAIR("需按键确认","KEYS REQUIRED"),UI_PAIR("压差异常","DELTA ERROR"),UI_PAIR("电流采样硬件异常","CHECK CURRENT HW")};
#if EL_CHARGE_GUARD
  if(!s->running&&(s->error||v->charge_field>=2)){
    num(a,s->config.cells);strcat(a,"S");
    row(c,UI_COPY("有保护板","BMS ONLY"),a);
    fixed(a,s->config.cutoff_mv,'V');row(c,UI_COPY("截止电压","CUTOFF"),a);
    fixed(a,s->config.limit_ma,'A');row(c,UI_COPY("充电电流","LIMIT"),a);
    c->error=s->error!=0;
    c->hint=s->error?UI_PICK(errors[s->error]):v->charge_field==2?
        UI_COPY("双键确认有保护板","BOTH: CONFIRM BMS"):UI_COPY("双键长按3秒启动","HOLD BOTH 3S");
    break;
  }
#endif
  if(!s->running&&v->charge_field<2){
   static const char *const fields[]={UI_PAIR("充电电流","CHARGE CURRENT"),UI_PAIR("截止电压","CUTOFF VOLTAGE")};
   c->settings=1;c->editing=1;c->subtitle=UI_PICK(fields[v->charge_field]);c->position=v->charge_field+1;c->total=EL_CHARGE_GUARD?4:3;
   fixed(a,v->charge_field==1?s->config.cutoff_mv:s->config.limit_ma,v->charge_field==1?'V':'A');
   row(c,c->subtitle,a);c->hint=UI_COPY("左右调 双键下一项","L/R:ADJUST BOTH:NEXT");
  }else{
   fixed(a,s->bat_mv,'V');row(c,UI_COPY("实测电压","ACT V"),a);
   fixed(a,s->current_ma,'A');row(c,UI_COPY("实测电流","ACT I"),a);
   fixed(a,s->running?s->live_limit_ma:s->config.limit_ma,'A');row(c,UI_COPY("充电电流","SET I"),a);
   c->hint=s->error?UI_PICK(errors[s->error]):s->running?(s->phase==CHARGE_REGULATE?UI_COPY("充电中 双键停止","CHARGING BOTH:STOP"):UI_PICK(phases[s->phase])):UI_COPY("双键开始 长按退出","BOTH:START HOLD:EXIT");
   c->error=s->error!=CHARGE_OK&&s->error!=CHARGE_CUTOFF&&s->error!=CHARGE_MODEL;
  }
  break;
 }
#endif
 case APP_SCREEN_SETTINGS:{
  c->settings=1;
  static const char *const fields[]={UI_PAIR("屏幕方向","DISPLAY ROTATION"),UI_PAIR("屏幕亮度","DISPLAY BRIGHTNESS"),
#if FEATURE_CALIBRATION
UI_PAIR("电压校准","VOLTAGE CAL."),UI_PAIR("电流校准","CURRENT CAL."),
#endif
UI_PAIR("界面主题","UNIT SELECTION"),UI_PAIR("恢复显示默认","RESET DISPLAY")};
  unsigned field=v->settings_field;
#if FEATURE_CALIBRATION
  if(field>=5)--field;
#else
  field=field>=5?field-3:field>=2?0:field;
#endif
  c->subtitle=UI_PICK(fields[field]);c->position=field+1;c->total=FEATURE_CALIBRATION?6:4;c->editing=v->settings_editing;c->selected=0;
  if(v->settings_field==0)row(c,UI_COPY("方向","ROTATE"),v->rotation?UI_COPY("180度","180 DEG"):UI_COPY("默认","DEFAULT"));
  else if(v->settings_field==1){unit(a,v->brightness,"%");row(c,UI_COPY("亮度","BRIGHT"),a);}
  else if(v->settings_field==5)row(c,UI_COPY("主题","UNIT"),ui_theme_get(v->theme)->name);
  else if(v->settings_field==6)row(c,UI_COPY("恢复显示","RESET"),v->settings_editing?UI_COPY("确认或取消","CONFIRM / CANCEL"):UI_COPY("保留测量校准","KEEP CALIBRATION"));
#if FEATURE_CALIBRATION
  else row(c,UI_COPY("校准","CAL."),UI_COPY("双键进入","BOTH:ENTER"));
#endif
  row(c,UI_COPY("保存","SAVE"),v->save_status==1?UI_COPY("等待空闲","WAIT IDLE"):v->save_status==2?UI_COPY("已保存","SAVED"):v->save_status==3?UI_COPY("保存失败","SAVE FAILED"):UI_COPY("未改动","UNCHANGED"));
  c->error=v->save_status==3;c->hint=v->save_status==1?UI_COPY("等待空闲保存","SAVE PENDING / IDLE"):v->save_status==3?UI_COPY("保存失败 请重试","SAVE FAILED / RETRY"):v->settings_editing?UI_COPY("左右调 双键确认","L/R:ADJUST BOTH:OK"):UI_COPY("左右选 双键进入","L/R:SELECT BOTH:ENTER");break;}
#if FEATURE_CALIBRATION
 case APP_SCREEN_CALIBRATION:
  c->title=v->calibration_kind?UI_COPY("电流校准","CURRENT CAL."):UI_COPY("电压校准","VOLTAGE CAL.");
  c->position=v->calibration_point+1;c->total=v->calibration_kind?3:4;
  if(!v->calibration_stage){
   row(c,UI_COPY("接线","WIRING"),v->calibration_kind?UI_COPY("调节负载","ADJUST LOAD"):UI_COPY("断开负载","UNPLUG LOAD"));
   row(c,UI_COPY("测点","POINTS"),v->calibration_kind?UI_COPY("间隔大于1A","3 POINTS / GAP >1A"):"5 / 10 / 15 / 20 V");
   c->hint=UI_COPY("双键开始 长按取消","BOTH:START HOLD:CANCEL");
  }else{
   fixed(a,v->calibration_request,v->calibration_kind?'A':'V');row(c,v->calibration_kind?UI_COPY("限流","LIMIT"):UI_COPY("申请","TARGET"),a);
   num(a,v->calibration_adc);row(c,"ADC",a);
   fixed(a,v->calibration_reference,v->calibration_kind?'A':'v');row(c,UI_COPY("实测值","METER"),a);
   c->editing=v->calibration_stage!=3;c->selected=v->calibration_stage==1?0:2;
   c->hint=v->calibration_stage==3?UI_COPY("采集中","SAMPLING"):v->calibration_stage==1?UI_COPY("左右调档 双键确认","L/R:TARGET BOTH:OK"):UI_COPY("左右调值 双键采集","L/R:METER BOTH:CAPTURE");
  }
  c->error=v->calibration_result;if(c->error)c->hint=v->calibration_result==4?UI_COPY("电流采样硬件异常","CHECK CURRENT HW"):v->calibration_result==3?UI_COPY("压差异常重新校准","RECHECK V MATCH"):v->calibration_result==2?UI_COPY("间隔大于1A","GAP MUST BE >1A"):UI_COPY("检查接线","CHECK INPUT / RETRY");break;
#endif
 default:row(c,UI_COPY("状态","STATE"),UI_COPY("功能预留","RESERVED"));row(c,UI_COPY("输出","OUTPUT"),UI_COPY("尚未开放","UNAVAILABLE"));break;
 }
}
