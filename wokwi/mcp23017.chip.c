// Wokwi Custom Chip - For docs and examples see:
// https://docs.wokwi.com/chips-api/getting-started
//
// SPDX-License-Identifier: MIT
// Copyright 2023 امل دويكات

#include "wokwi-api.h"
#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

enum { DIR=0, POL=2, EN=4, DEF=6, CON=8, IOC=10,
       PULL=12, FLAG=14, CAP=16, GPIO=18, LAT=20 };
typedef struct {
  uint8_t r[22], ptr, previous[2];
  bool first, updating;
  pin_t io[2][8], irq[2], reset, addr[3];
} state_t;

static uint8_t raw_port(state_t *s, int p) {
  uint8_t v=0;
  for(int b=0;b<8;b++) if(pin_read(s->io[p][b])) v|=1u<<b;
  return v;
}
static uint8_t gpio_value(state_t *s, int p) {
  return raw_port(s,p) ^ (s->r[POL+p] & s->r[DIR+p] & 0x7f);
}
static void drive_irq(state_t *s) {
  bool a=s->r[FLAG]!=0, b=s->r[FLAG+1]!=0;
  if(s->r[IOC]&0x40) a=b=a||b;
  bool active[2]={a,b};
  for(int p=0;p<2;p++) {
    if(s->r[IOC]&4) {
      pin_mode(s->irq[p],active[p]?OUTPUT_LOW:INPUT);
    } else {
      pin_mode(s->irq[p],OUTPUT);
      bool high=(s->r[IOC]&2)!=0;
      pin_write(s->irq[p],active[p]?high:!high);
    }
  }
}
static void check_irq(state_t *s) {
  if(s->updating || !pin_read(s->reset)) return;
  for(int p=0;p<2;p++) {
    uint8_t v=raw_port(s,p), mode=s->r[CON+p];
    uint8_t changes=((v^s->r[DEF+p])&mode)|((v^s->previous[p])&~mode);
    uint8_t pending=changes & s->r[EN+p] & s->r[DIR+p] & 0x7f;
    if(!s->r[FLAG+p] && pending) {
      s->r[FLAG+p]=pending;
      s->r[CAP+p]=gpio_value(s,p);
    }
  }
  drive_irq(s);
}
static void clear_irq(state_t *s, int p) {
  s->r[FLAG+p]=0;
  s->previous[p]=raw_port(s,p);
  check_irq(s); // DEFVAL mismatch may keep the interrupt asserted.
}
static void sync_pins(state_t *s) {
  s->updating=true;
  for(int p=0;p<2;p++) for(int b=0;b<8;b++) {
    if(s->r[DIR+p]&(1u<<b))
      pin_mode(s->io[p][b],(s->r[PULL+p]&(1u<<b))?INPUT_PULLUP:INPUT);
    else {
      pin_mode(s->io[p][b],OUTPUT);
      pin_write(s->io[p][b],(s->r[LAT+p]>>b)&1);
    }
  }
  s->updating=false;
}
static void reset_device(state_t *s) {
  memset(s->r,0,sizeof(s->r));
  s->r[DIR]=s->r[DIR+1]=0xff;
  s->ptr=0; s->first=true;
  sync_pins(s);
  for(int p=0;p<2;p++) s->previous[p]=raw_port(s,p);
  drive_irq(s);
}
static int mapped(state_t *s) {
  if(!(s->r[IOC]&0x80)) return s->ptr<22?s->ptr:-1;
  int p=(s->ptr>>4)&1, reg=s->ptr&15;
  return s->ptr<=0x1a && reg<=10 ? reg*2+p : -1;
}
static void advance(state_t *s) {
  if(s->r[IOC]&0x20) {
    // BANK=0 byte mode toggles between the two ports of a register pair.
    if(!(s->r[IOC]&0x80)) s->ptr^=1;
  } else if(s->r[IOC]&0x80) {
    s->ptr = s->ptr==0x1a ? 0 : s->ptr+1;
  } else s->ptr=(s->ptr+1)%22;
}
static bool connect_cb(void *data,uint32_t address,bool read) {
  state_t *s=data;
  uint8_t own=0x20;
  for(int b=0;b<3;b++) if(pin_read(s->addr[b])) own|=1u<<b;
  if(!pin_read(s->reset) || address!=own) return false;
  s->first=!read;
  return true;
}
static uint8_t read_cb(void *data) {
  state_t *s=data;
  int r=mapped(s);
  uint8_t v=0;
  if(r>=0) {
    v=(r==GPIO || r==GPIO+1)?gpio_value(s,r-GPIO):s->r[r];
    if(r==GPIO || r==GPIO+1) clear_irq(s,r-GPIO);
    if(r==CAP || r==CAP+1) clear_irq(s,r-CAP);
  }
  advance(s);
  return v;
}
static bool write_cb(void *data,uint8_t v) {
  state_t *s=data;
  if(s->first) { s->ptr=v; s->first=false; return true; }
  int r=mapped(s);
  if(r>=0 && !(r>=FLAG && r<=CAP+1)) {
    if(r==IOC || r==IOC+1) s->r[IOC]=s->r[IOC+1]=v&0xfe;
    else if(r==GPIO || r==GPIO+1) s->r[LAT+r-GPIO]=v;
    else s->r[r]=v;
    sync_pins(s);
    if(r==EN || r==EN+1) s->previous[r-EN]=raw_port(s,r-EN);
    check_irq(s);
  }
  advance(s);
  return true;
}
static void pin_change(void *data,pin_t pin,uint32_t value) {
  (void)pin; (void)value;
  check_irq(data);
}
static void reset_change(void *data,pin_t pin,uint32_t value) {
  (void)pin;
  if(!value) reset_device(data);
}
void chip_init(void) {
  state_t *s=calloc(1,sizeof(*s));
  const char *names[2][8]={
    {"GPA0","GPA1","GPA2","GPA3","GPA4","GPA5","GPA6","GPA7"},
    {"GPB0","GPB1","GPB2","GPB3","GPB4","GPB5","GPB6","GPB7"}};
  for(int p=0;p<2;p++) for(int b=0;b<8;b++) s->io[p][b]=pin_init(names[p][b],INPUT);
  s->irq[0]=pin_init("INTA",OUTPUT_HIGH);
  s->irq[1]=pin_init("INTB",OUTPUT_HIGH);
  s->reset=pin_init("RESET",INPUT_PULLUP);
  s->addr[0]=pin_init("A0",INPUT);
  s->addr[1]=pin_init("A1",INPUT);
  s->addr[2]=pin_init("A2",INPUT);
  reset_device(s);
  const pin_watch_config_t w={.edge=BOTH,.pin_change=pin_change,.user_data=s};
  const pin_watch_config_t rst={.edge=BOTH,.pin_change=reset_change,.user_data=s};
  for(int p=0;p<2;p++) for(int b=0;b<8;b++) pin_watch(s->io[p][b],&w);
  pin_watch(s->reset,&rst);
  const i2c_config_t cfg={.address=0,.scl=pin_init("SCL",INPUT),
    .sda=pin_init("SDA",INPUT),.connect=connect_cb,.read=read_cb,
    .write=write_cb,.user_data=s};
  i2c_init(&cfg);
}
