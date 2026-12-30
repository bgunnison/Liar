"""Generate Liar's VSTGUI description. No runtime dependency on OverFilter."""
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
tags = {"Root::Select": "0", "Root::Mute": "113"}
slots = ["Tune", "Loud", "Wave", "Mod", "Pan", "Enable", "Fine", "Note", "Attack", "Decay"]
active_slots = ["Tune", "Loud", "Wave", "Mod", "Pan", "Fine", "Attack", "Decay"]
slider_order = ["Tune", "Fine", "Loud", "Wave", "Mod", "Pan", "Attack", "Decay"]
for v in range(8):
    tags[f"Select::{v+1}"] = str(300+v)
    for s, name in enumerate(slots):
        tags[f"Osc{v+1}::{name}"] = str(1+v*6+s if s<6 else 114+v*4+s-6)
    tags[f"Osc{v+1}::Frequency"] = str(1100+v)
for s, name in enumerate(active_slots):
    tags[f"Active::{name}"] = str(1000+s)
for row in range(8):
    for col in range(8):
        tags[f"Mod::{col+1}to{row+1}"] = str(49+row*8+col)

def view(cls, x, y, w, h, **attrs):
    a = {"class": cls, "origin": f"{x}, {y}", "size": f"{w}, {h}", **attrs}
    return {"attributes": a}

def label(text, x, y, w, h=18, **attrs):
    return view("CTextLabel", x,y,w,h, **{"title":text, "font":"Default",
        "font-color":"Text", "back-color":"~ BlackCColor", "frame-color":"~ BlackCColor",
        "text-alignment":"center", "style-no-frame":"true", "mouse-enabled":"false", **attrs})

def button(title, tag, x,y,w,h=20, color="Green", **attrs):
    return view("CTextButton",x,y,w,h, title=title, **{
        "control-tag":tag, "font":"Default", "frame-color":"~ GreyCColor",
        "frame-color-highlighted":f"~ {color}CColor", "frame-width":"1",
        "gradient":"Button Off", "gradient-highlighted":f"Button {color}",
        "text-color":"Text", "text-color-highlighted":"~ BlackCColor" if color=="Green" else "Text",
        "text-alignment":"center", "transparent":"false", "wants-focus":"true",
        "round-radius":"2", "kick-style":"false", "wheel-inc-value":"0", **attrs})

children = {}
def add(name, v):
    children[name]=v

add("Logo",view("CAutoAnimation",10,4,80,60, bitmap="LogoAnim", **{
    "bitmap-offset":"0, 0", "animation-time":"80", "default-value":"0.5",
    "min-value":"0", "max-value":"30", "transparent":"true", "mouse-enabled":"false"}))
add("Title",label("Liar",285,4,80,24,font="Title",**{"font-color":"~ GreenCColor"}))
add("SelectLabel",label("Select oscillator",239,43,172,22,font="Title"))
add("Mute",button("M","Root::Mute",604,43,26,22,color="Red",**{"tooltip":"Mute the complete output"}))

selector=view("CViewContainer",12,76,626,22,**{
    "sub-controller":"LiarSelector", "transparent":"true", "background-color":"~ TransparentCColor"})
selector["children"]={}
for v in range(8):
    x=round(v*78.5)
    selector["children"][f"Select{v+1}"]=button(str(v+1),f"Select::{v+1}",x+16,0,42,22)
    add(f"Tune{v+1}",view("CParamDisplay",12+x,102,74,14,**{
        "control-tag":f"Osc{v+1}::Frequency", "font":"Default", "font-color":"Text",
        "back-color":"~ TransparentCColor", "frame-color":"~ TransparentCColor",
        "transparent":"true", "style-no-frame":"true", "text-alignment":"center", "mouse-enabled":"false"}))
    add(f"Enable{v+1}",button("E",f"Osc{v+1}::Enable",12+x+24,120,26,18,
        **{"tooltip":f"Oscillator {v+1}: green E stays on; otherwise the MIDI note below triggers it"}))
    add(f"Note{v+1}",view("CTextEdit",12+x+8,143,58,21,**{
        "control-tag":f"Osc{v+1}::Note", "font":"Default", "font-color":"Text",
        "back-color":"~ BlackCColor", "frame-color":"~ GreyCColor", "frame-width":"1",
        "text-alignment":"center", "wants-focus":"true", "immediate-text-change":"false",
        "tooltip":"MIDI trigger note. Type a name such as A2, C#3, or a MIDI number. Live names: C3 = 60."}))
add("Selector",selector)

tips={
    "Tune":"Oscillator frequency: 60 Hz to 10 kHz. Type Hz or kHz in the value box.",
    "Fine":"Fine tune: -100 to +100 cents around TUNE. The frequency above includes this offset.",
    "Loud":"Voice level; also scales its modulation output. Minimum is silent.",
    "Wave":"Continuous morph: sine at 0%, triangle at 50%, square at 100%.",
    "Mod":"Amount this oscillator sends to enabled cells in its output column.",
    "Pan":"Constant-power stereo position. Modulation is taken before pan.",
    "Attack":"MIDI note-on fade-in: 1 ms to 10 s. Sound stays on while the note is held.",
    "Decay":"MIDI note-off fade-out: 1 ms to 10 s. E keeps the voice continuously on.",
}
for s,name in enumerate(slider_order):
    y=178+s*28
    add(f"{name}Label",label("FINE TUNE" if name=="Fine" else name.upper(),12,y,90,20))
    add(f"{name}Slider",view("CSlider",118,y,402,20,**{
        "control-tag":f"Active::{name}", "orientation":"horizontal", "draw-back":"true",
        "draw-back-color":"~ BlackCColor", "draw-frame":"true", "draw-frame-color":"~ GreyCColor",
        "draw-value":"true", "draw-value-color":"~ GreyCColor", "draw-value-from-center":"true" if name in ("Pan","Fine") else "false",
        "frame-width":"1", "mode":"use global", "transparent":"false", "wants-focus":"true",
        "wheel-inc-value":"0.001", "zoom-factor":"20", "tooltip":tips[name]}))
    add(f"{name}Value",view("CTextEdit",528,y,102,20,**{
        "control-tag":f"Active::{name}", "font":"Default", "font-color":"Text",
        "back-color":"~ BlackCColor", "frame-color":"~ GreyCColor", "frame-width":"1",
        "style-no-frame":"false", "text-alignment":"center", "transparent":"false",
        "wants-focus":"true", "immediate-text-change":"false", "tooltip":tips[name]}))

add("MatrixTitle",label("MOD MATRIX - OUTPUT COLUMNS",118,410,512,18))
add("InputAxis",label("INPUT ROWS",12,432,90,18))
for col in range(8):
    add(f"Output{col+1}",label(str(col+1),118+col*64,432,58,18))
for row in range(8):
    y=456+row*22
    add(f"Input{row+1}",label(f"OSC {row+1}",12,y,90,20))
    for col in range(8):
        add(f"Route{col+1}to{row+1}",button(" ",f"Mod::{col+1}to{row+1}",118+col*64,y,58,20,
            **{"round-radius":"0", "tooltip":f"Output {col+1} modulates input {row+1}"}))
add("Help",label("E = continuous on. Otherwise play its MIDI note. Matrix: column output to row input.",12,640,618,18,
    **{"back-color":"~ TransparentCColor"}))

doc={"vstgui-ui-description":{
    "version":"1",
    "bitmaps":{"LogoAnim":{"mulitframe-frames-per-row":"30","multiframe-num-frames":"30","multiframe-size":"80, 60","path":"logo_strip.png"}},
    "fonts":{"Default":{"font-name":"Arial","size":"11"},"Title":{"font-name":"Arial","size":"16","bold":"true"}},
    "colors":{"Text":"#ffffffff","BlueCColor":"#000affff","BlackCColor":"#000000ff","GreyCColor":"#969696ff",
              "RedCColor":"#c61624ff","GreenCColor":"#00ff23ff","TransparentCColor":"#00000000"},
    "gradients":{f"Button {name}":[{"rgba":color,"start":"0"},{"rgba":color,"start":"1"}]
                 for name,color in [("Off","#000000ff"),("Green","#00ff23ff"),("Red","#c61624ff")]},
    "control-tags":tags,
    "templates":{"view":{"attributes":{"class":"CViewContainer","origin":"0, 0","size":"650, 666",
        "background-color":"~ BlueCColor","background-color-draw-style":"filled and stroked","transparent":"false"},"children":children}}
}}
output=ROOT/"vst3"/"liar.uidesc"
output.write_text(json.dumps(doc,indent=2)+"\n",encoding="utf-8")
print(f"Generated {output}: 8 voices, 64 directed routing switches")
