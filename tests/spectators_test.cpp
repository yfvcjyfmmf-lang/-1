#include "spectators_window.h"
#include "original_primitive.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <cstring>
using namespace menu;
struct Memory {
    std::vector<unsigned char> bytes=std::vector<unsigned char>(0x100000);
    template<class T> void Put(std::uintptr_t a,T v){assert(a+sizeof v<=bytes.size());std::memcpy(bytes.data()+a,&v,sizeof v);}
    template<class T> bool Read(std::uintptr_t a,T& v){if(a+sizeof v>bytes.size())return false;std::memcpy(&v,bytes.data()+a,sizeof v);return true;}
    void Name(std::uintptr_t a,const char* name){std::memcpy(bytes.data()+a,name,std::strlen(name)+1);}
};
static std::size_t Setting(const char* id){for(std::size_t i=0;i<WorldMiscSpecs.size();++i)if(std::string(WorldMiscSpecs[i].id)==id)return i;assert(false);return 0;}
static float PF(const wm::OriginalPrimitive& p,int offset){float f;auto v=p.data[offset/4];std::memcpy(&f,&v,4);return f;}
static void Save(const Canvas& c,const std::filesystem::path& path){std::ofstream f(path,std::ios::binary);f<<"P6\n"<<c.width<<" "<<c.height<<"\n255\n";for(std::size_t i=0;i<c.rgba.size();i+=4)f.write((const char*)c.rgba.data()+i,3);}
int main(int argc,char**argv){
    Memory m;SpectatorsContext context;context.entities=0x1000;context.valid=true;
    auto& o=context.offsets;
    o.localFlag=0x10;o.pawnHandle=0x14;o.observerPawn=0x18;o.controllerPawn=0x1c;
    o.name=0x30;o.team=0x20;o.steamID=0xb8;o.observerServices=0x28;o.observerTarget=0x14;o.observerMode=0x10;o.moveType=0x48;
    m.Put<std::uintptr_t>(context.entities,0x2000);m.Put<std::uintptr_t>(0x2010,0x3000);
    auto controller=[&](int slot){return std::uintptr_t(0x20000+slot*0x200);};
    auto pawn=[&](int index){return std::uintptr_t(0x40000+index*0x200);};
    auto observer=[&](int slot){return std::uintptr_t(0x70000+slot*0x100);};
    for(int slot=1;slot<=5;++slot){
        const auto c=controller(slot);const int index=99+slot,obsIndex=199+slot;
        m.Put<std::uintptr_t>(0x3000+slot*0x70,c);
        m.Put<std::uint8_t>(c+o.localFlag,slot==1);
        m.Put<std::uint32_t>(c+o.pawnHandle,index);
        m.Put<std::uint32_t>(c+o.observerPawn,obsIndex);
        m.Put<std::uint32_t>(c+*o.controllerPawn,slot==1?index:obsIndex);
        m.Put<std::uintptr_t>(0x3000+index*0x70,pawn(index));
        m.Put<std::uintptr_t>(0x3000+obsIndex*0x70,pawn(obsIndex));
        m.Put<std::uintptr_t>(pawn(obsIndex)+o.observerServices,observer(slot));
        m.Put<std::uint8_t>(pawn(obsIndex)+*o.moveType,SpectatorsMoveTypeObserver);
        m.Put<std::uint8_t>(pawn(obsIndex)+o.team,slot%2?2:3);
        m.Put<std::uint8_t>(observer(slot)+o.observerMode,slot==4?6:2);
        m.Put<std::uint32_t>(observer(slot)+o.observerTarget,slot==3?102:100);
        m.Put<std::uint64_t>(c+*o.steamID,slot==5?0:76561198000000000ull+slot);
        m.Name(c+o.name,(slot==2?"Watcher CT":slot==5?"Bot T":"Other"));
    }
    auto reader=[&](std::uintptr_t a,auto& v){return m.Read(a,v);};
    auto frame=SpectatorsCollect(reader,context);
    assert(frame.valid && frame.entries.size()==2 && frame.entries[0].slot==2 && frame.entries[1].slot==5);
    assert(frame.entries[0].team==3 && frame.entries[1].steamID==0);
    auto noLegacy=context;noLegacy.offsets.observerPawn=0;
    assert(noLegacy.offsets.Valid() && SpectatorsCollect(reader,noLegacy).entries.size()==2);
    // Unresolvable m_hPawn falls back to m_hObserverPawn rather than losing row.
    m.Put<std::uint32_t>(controller(2)+*o.controllerPawn,400);
    frame=SpectatorsCollect(reader,context);assert(frame.valid && frame.entries.size()==2 && frame.observerFallbacks>=1);
    // When local player is dead, follow the local observer target as well.
    m.Put<std::uint32_t>(controller(1)+*o.controllerPawn,200);
    m.Put<std::uint32_t>(observer(1)+o.observerTarget,102);
    frame=SpectatorsCollect(reader,context);assert(frame.valid && frame.observedIndex==102 && frame.entries.size()==3);
    m.Put<std::uint32_t>(controller(1)+*o.controllerPawn,100);
    // Non-player targets, missing schema and races must never produce stale rows.
    m.Put<std::uint32_t>(observer(2)+o.observerTarget,499);
    frame=SpectatorsCollect(reader,context);assert(frame.valid && frame.entries.size()==1);
    auto invalid=context;invalid.valid=false;assert(!SpectatorsCollect(reader,invalid).valid);
    int rootReads=0;
    auto racing=[&](std::uintptr_t a,auto& v){if(a==context.entities && ++rootReads>1)return false;return m.Read(a,v);};
    frame=SpectatorsCollect(racing,context);assert(!frame.valid && frame.entries.empty());
    assert(SpectatorsTruncateName(std::string(40,'x')).size()==34);
    const auto primitive=wm::MakeOriginalIndicatorLine(3,24,{.9f,.8f,.6f,.86f},8,10);
    assert(primitive.data[0]==3 && primitive.data[3]==1 && primitive.data[0xdc/4]==6);
    const float stops[]={0,.1f,.5f,.5f,.9f,1};
    for(int i=0;i<6;++i){assert(PF(primitive,0x160+4*i)==stops[i]);assert((PF(primitive,0xe0+16*i+12)>0)==(i==2||i==3));}
    assert(PF(primitive,0x48)==10 && PF(primitive,0x3c)<PF(primitive,0x10c));
    if(argc>1){
        Fonts fonts(argv[1]);Settings cfg;cfg.blur=false;
        cfg.worldMisc.value[Setting("spectators")]=1;
        SpectatorsWindow ui;PresetsUI paint;
        SpectatorsFrame sample;sample.valid=true;
        sample.entries.push_back({2,"Watcher CT",3,76561198000000002ull,{}});
        sample.entries.push_back({5,"Bot T",2,0,{}});
        auto labels=[](const std::string& key){const auto& strings=DefaultLanguageStrings();auto it=strings.find(key);return DecodeUTF8(it==strings.end()?key:it->second);};
        auto measure=[&](bool menu){paint.layers.clear();ui.Measure(paint,fonts,cfg,640,480,menu,labels);};
        ui.Update(sample);
        for(int i=0;i<32;++i){ui.Tick(1.f/60);measure(true);}
        assert(ui.LiveCount()==2 && paint.layers.size()==1);
        int lines=0;for(const auto& d:paint.layers[0].draw)if(d.indicatorLine){++lines;assert(d.indicatorGlow==10 && d.box.w==3);}
        assert(lines==2);
        assert(ui.Pointer(ui.header.x+4,ui.header.y+4,true));ui.Move(100,100);ui.Pointer(100,100,false);
        measure(true);assert(ui.positioned);
        if(argc>2){
            std::filesystem::create_directories(argv[2]);
            auto render=[&](const char* name){Canvas c(640,480);for(int y=0;y<c.height;++y)for(int x=0;x<c.width;++x)c.Blend(x,y,{.08f,.105f,.13f,1});RenderPresetsCPU(c,fonts,cfg,paint);Save(c,std::filesystem::path(argv[2])/name);};
            ui.positioned=false;measure(true);render("spectators_dark.ppm");
            cfg.theme=1;measure(true);render("spectators_light.ppm");cfg.theme=0;
            for(int i=0;i<32;++i){ui.Tick(1.f/60);measure(false);}render("spectators_closed_menu.ppm");
        }
        // Steam identity reuse clears an old face even when new avatar is pending.
        auto avatar=std::make_shared<ProfileImage>();avatar->width=avatar->height=1;avatar->rgba={255,0,0,255};
        sample.entries[0].avatar=avatar;ui.Apply(sample,0);assert(ui.rows[0].avatar);
        sample.entries[0].steamID++;sample.entries[0].avatar.reset();ui.Apply(sample,0);assert(!ui.rows[0].avatar);
        SpectatorsFrame transient;transient.transient=true;
        for(int i=0;i<36;++i){if(i%3==0)ui.Update(transient);ui.Tick(1.f/60);measure(false);}
        assert(ui.LiveCount()==0); // 0.5 seconds of real elapsed time, not sample count.
        cfg.worldMisc.value[Setting("spectators")]=0;
        ui.Tick(1);measure(false);ui.Tick(1);measure(false);assert(ui.visibility.value==0);
    }
    std::cout<<"Spectators engine/material/window tests PASS\n";
}
