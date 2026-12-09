#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compile the actual patched mergeTouchPad/pollPad functions with SDL stubs.
Run: python test_touch_merge.py --repo /path/to/WebBlueMSX-Plus
Requires a C compiler (cc/gcc/clang); no Emscripten or SDL required.
"""
import argparse
from pathlib import Path
import subprocess, tempfile

parser=argparse.ArgumentParser()
parser.add_argument('--repo',type=Path,default=Path.cwd())
parser.add_argument('--cc',default='cc')
args=parser.parse_args()
source=(args.repo/'src/platform/arch_input.c').read_text(encoding='utf-8')
def function(name):
    start=source.index('static void '+name+'(void)')
    end=source.index('\n}',start)+2
    return source[start:end]

stub=r'''
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
typedef int16_t Sint16;
typedef int SDL_GameController;
enum { EC_JOY1_UP=0, EC_JOY1_DOWN, EC_JOY1_LEFT, EC_JOY1_RIGHT, EC_JOY1_BUTTON1, EC_JOY1_BUTTON2 };
enum { SDL_CONTROLLER_AXIS_LEFTX, SDL_CONTROLLER_AXIS_LEFTY };
enum { SDL_CONTROLLER_BUTTON_DPAD_LEFT, SDL_CONTROLLER_BUTTON_DPAD_RIGHT, SDL_CONTROLLER_BUTTON_DPAD_UP, SDL_CONTROLLER_BUTTON_DPAD_DOWN, SDL_CONTROLLER_BUTTON_A, SDL_CONTROLLER_BUTTON_X, SDL_CONTROLLER_BUTTON_B, SDL_CONTROLLER_BUTTON_Y };
static int eventMap[256], keyboardJoy[6];
static SDL_GameController *pad;
static unsigned mask;
static Sint16 axes[2];
static int buttons[8];
static int webReadTouchMask(void) {return (int)mask;}
static Sint16 SDL_GameControllerGetAxis(SDL_GameController *p,int a){(void)p;return axes[a];}
static int SDL_GameControllerGetButton(SDL_GameController *p,int b){(void)p;return buttons[b];}
'''
main=r'''
static unsigned observed(void) {
    unsigned bits=0;
    for (int i=0;i<6;i++) if(eventMap[i]) bits|=1u<<i;
    return bits;
}
static void expect(unsigned x){pollPad(); assert(observed()==x);}
int main(void){
    mask=63; expect(63); mask=0; expect(0);
    keyboardJoy[EC_JOY1_UP]=1; keyboardJoy[EC_JOY1_BUTTON1]=1;
    mask=1|8|16|32; expect(1|8|16|32);
    mask=0; expect(1|16);
    memset(keyboardJoy,0,sizeof(keyboardJoy)); expect(0);
    SDL_GameController fake=1; pad=&fake;
    axes[SDL_CONTROLLER_AXIS_LEFTX]=-9000;
    buttons[SDL_CONTROLLER_BUTTON_B]=1;
    mask=4|1|16|32; expect(4|1|16|32);
    mask=0; expect(4|32);
    keyboardJoy[EC_JOY1_DOWN]=1; expect(4|2|32);
    axes[SDL_CONTROLLER_AXIS_LEFTX]=0;buttons[SDL_CONTROLLER_BUTTON_B]=0;
    mask=32; expect(2|32); mask=0; expect(2);
    buttons[SDL_CONTROLLER_BUTTON_Y]=1; expect(2|32);
    pad=NULL; expect(2); memset(keyboardJoy,0,sizeof(keyboardJoy)); expect(0);
    puts("PASS C merge: touch only, keyboard+touch, physical pad+touch, release isolation, pad removal");
    return 0;
}
'''
with tempfile.TemporaryDirectory() as tmp:
    file=Path(tmp)/'test.c'; exe=Path(tmp)/'test'
    file.write_text(stub+function('mergeTouchPad')+'\n'+function('pollPad')+'\n'+main)
    subprocess.run([args.cc,'-std=c99','-Wall','-Wextra','-Werror',str(file),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
