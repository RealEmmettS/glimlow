#include "renderer.h"
#include "options.h"
#include "journey.h"
#include <cstdio>
#include <fstream>
#include <vector>
#include <chrono>
#include <thread>
#include <iostream>
#include <psapi.h>
#include <sstream>

using namespace sf;
using Clock=std::chrono::steady_clock;

struct Surface {
    Size size;
    ComPtr<ID3D11Texture2D> texture,readable;
    ComPtr<ID3D11RenderTargetView> target;
    Surface(Renderer& r, Size s) : size(s) {
        D3D11_TEXTURE2D_DESC d{};
        d.Width=s.w;d.Height=s.h;d.MipLevels=1;d.ArraySize=1;
        d.Format=DXGI_FORMAT_R8G8B8A8_UNORM;
        d.SampleDesc.Count=1;d.BindFlags=D3D11_BIND_RENDER_TARGET;
        check(r.device->CreateTexture2D(&d,nullptr,&texture),"Cannot allocate texture");
        check(r.device->CreateRenderTargetView(texture.Get(),nullptr,&target),"Cannot create target");
        d.Usage=D3D11_USAGE_STAGING;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;d.BindFlags=0;
        check(r.device->CreateTexture2D(&d,nullptr,&readable),"Cannot allocate readback");
    }
    void copy(Renderer& r, std::ostream& out) {
        r.ctx->CopyResource(readable.Get(),texture.Get());
        D3D11_MAPPED_SUBRESOURCE mapped{};
        check(r.ctx->Map(readable.Get(),0,D3D11_MAP_READ,0,&mapped),"Cannot read frame");
        for(unsigned y=0;y<size.h;y++) out.write(static_cast<const char*>(mapped.pData)+y*mapped.RowPitch,size.w*4);
        r.ctx->Unmap(readable.Get(),0);
        if(!out.good()) throw std::runtime_error("Cannot write frames");
    }
};

void require(bool ok) {if(!ok) throw std::runtime_error("Verification failed");}
void verify() {
    require(brightness(true,1200)==1 && brightness(false,86400)==1);
    require(std::abs(brightness(true,1500)-.61)<.001 && std::abs(brightness(true,1800)-.22)<.001);
    require(brightness(true,999999)==brightness(true,1800));
    for(int bits=0;bits<8;++bits) require(stayAwake(bits&1,bits&2,bits&4)==(bits==7));
    require(resolution(3840,2160,1).w==1920 && resolution(600,800,1).h==800);
    wchar_t name[]=L"ScreenFractal.scr", preview[]=L"/P", hw[]=L"442", config[]=L"/c:12", start[]=L"/s";
    wchar_t* args[]={name,preview,hw};
    require(parse(1,args,true).mode==Mode::Settings && parse(1,args,false).mode==Mode::App);
    require(parse(2,args,true).mode==Mode::Invalid && parse(3,args,true).mode==Mode::Preview);
    args[1]=config;
    require(parse(2,args,true).mode==Mode::Settings);
    args[1]=start;
    require(parse(2,args,true).mode==Mode::Saver);
    for(double t:{0., 86399.99, 31557600., 3155760000.}) {
        auto a=frame(t,0,1),b=frame(t+1./30,0,1),c=frame(t,1,1);
        require(std::hypot(a.camera.x-b.camera.x,a.camera.y-b.camera.y)<.01);
        require(a.waves.x!=b.waves.x && a.camera.x!=c.camera.x);
    }
    std::mt19937 rng{3};
    Journey first,second;
    for(int n=0;n<2000;n++) {
        double t=420+n*.21;
        auto current=first.weights(t,0,Art::Evolve);
        int a=first.shuffle(t,0,Art::Evolve,rng,-1);
        int b=second.shuffle(t,1,Art::Evolve,rng,a);
        require(a!=b && first.weights(t,0,Art::Evolve)==current);
        require(current[a]<*std::max_element(current.begin(),current.end()) || current[a]<=.5f);
        require(first.weights(t+2.6,0,Art::Evolve)[a]>.9999);
        require(second.weights(t+2.6,1,Art::Evolve)[b]>.9999);
    }
    for(int n=0;n<=86400;++n) {
        auto a=Journey{}.weights(n*5.,0,Art::Evolve),b=Journey{}.weights(n*5.+1./30,0,Art::Evolve);
        for(int i=0;i<3;++i) require(std::abs(a[i]-b[i])<.001);
    }
    puts("PASS: clocks, screens, resolution, AC state, dimming, .scr arguments, continuous morphs and shuffling");
}

double cpuTime() {
    FILETIME created,exited,kernel,user;
    GetProcessTimes(GetCurrentProcess(),&created,&exited,&kernel,&user);
    auto seconds=[](FILETIME t) {return (t.dwHighDateTime*4294967296.+t.dwLowDateTime)/1e7;};
    return seconds(kernel)+seconds(user);
}
void status(unsigned frames,double elapsed) {
    PROCESS_MEMORY_COUNTERS_EX mem{};
    GetProcessMemoryInfo(GetCurrentProcess(),reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&mem),sizeof mem);
    DWORD handles=0;
    GetProcessHandleCount(GetCurrentProcess(),&handles);
    printf("%u frames, %.2f s, %.2f MiB private, %.2f MiB working set, %lu handles\n",
        frames,elapsed,mem.PrivateUsage/1048576.,mem.WorkingSetSize/1048576.,handles);
    fflush(stdout);
}
void runSoak(Renderer& r,bool fast) {
    const Size s=fast?Size{160,90}:Size{640,360};
    Surface surf(r,s);
    auto start=Clock::now();
    const unsigned total=8*60*60*30;
    for(unsigned n=0;n<total;n++) {
        double t=n/30.;
        if (!fast) std::this_thread::sleep_until(start+std::chrono::duration<double>(t));
        auto f=frame(t,0,float(s.w)/s.h,brightness(true,t));
        auto stage=phase(t,0); f.mix.x=stage.amount;
        r.draw(surf.target.Get(),s,f,stage.art);
        if(n%18000==0 || n==total-1 || n==300) {
            std::ostringstream out;
            surf.copy(r,out);
            require(out.str().size()==s.w*s.h*4);
            status(n+1,std::chrono::duration<double>(Clock::now()-start).count());
        } else if(!fast) r.ctx->Flush();
        check(r.device->GetDeviceRemovedReason(),"GPU removed");
    }
    puts("Completed 8 hours of animation");
}
void benchmark(Renderer& r) {
    for (int displays:{1,2}) for(int art=0;art<6;art++) {
        Size s{1920,1080};
        Surface a(r,s),b(r,s);
        Timing timing(r);
        std::vector<double> times;
        auto start=Clock::now();
        double cpu=cpuTime();
        for(int i=0;i<330;++i) {
            if(i==30) {start=Clock::now();cpu=cpuTime();}
            timing.begin(r);
            for(int j=0;j<displays;++j) {
                auto f=frame(i*.7,j,16.f/9);
                f.mix.x=i/330.f;
                r.draw(j?b.target.Get():a.target.Get(),s,f,Art(art));
            }
            timing.end(r);
            r.ctx->Flush();
            double ms=timing.result(r);
            if(ms>0 && i>=30) times.push_back(ms);
            std::this_thread::sleep_until(start+std::chrono::duration<double>((i<30?i+1:i-29)/30.));
        }
        double wall=std::chrono::duration<double>(Clock::now()-start).count();
        cpu=(cpuTime()-cpu)*100/wall/std::thread::hardware_concurrency();
        require(!times.empty());
        std::sort(times.begin(),times.end());
        printf("%d x 1080p, mode %d: median %.3f ms, p95 %.3f ms, %.3f%% CPU, %.2f fps, %zu timings\n",
               displays,art+1,times[times.size()/2],times[times.size()*95/100],cpu,300/wall,times.size());
        status(300,wall);
    }
}
int main(int argc,char** argv) try {
    if(argc==2 && std::string(argv[1])=="verify") {verify();return 0;}
    if(argc<2) throw std::runtime_error("Expected verify, capture, bench or soak");
    Renderer r;
    std::wcerr<<r.name<<std::endl;
    std::string cmd=argv[1];
    if(cmd=="bench") { benchmark(r);return 0; }
    if(cmd=="soak") { runSoak(r,argc==3 && std::string(argv[2])=="--fast");return 0; }
    if(cmd=="capture" && argc>=10) {
        // File, width, height, art 1..3, start seconds, frames, seconds/frame, display, brightness.
        std::ofstream out(argv[2],std::ios::binary);
        const Size s{unsigned(std::stoi(argv[3])),unsigned(std::stoi(argv[4]))};
        Surface surf(r,s);
        int index=std::stoi(argv[5])-1;require(index>=-1&&index<6);
        for(int n=0;n<std::stoi(argv[7]);n++) {
            double t=std::stod(argv[6])+n*std::stod(argv[8]);
            int screen=std::stoi(argv[9]);
            auto data=frame(t,screen,float(s.w)/s.h,argc>10?std::stof(argv[10]):1.f);
            auto state=phase(t,screen);
            data.mix.x=index<0?state.amount:(argc>11?std::stof(argv[11]):n/float(std::max(1,std::stoi(argv[7])-1)));
            r.draw(surf.target.Get(),s,data,index<0?state.art:Art(index));
            surf.copy(r,out);
        }
        return 0;
    }
    throw std::runtime_error("Invalid arguments");
} catch (const std::exception& e) {
    std::cerr<<e.what()<<std::endl; return 1;
}
