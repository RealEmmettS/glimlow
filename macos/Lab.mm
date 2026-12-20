#import "Canvas.h"
#include <vector>
#include <chrono>
#include <string>
#include <sys/resource.h>
int main(int argc,char **argv) { @autoreleasepool {
    auto device=MTLCreateSystemDefaultDevice();
    if(!device) { puts("Metal unavailable"); return 77; }
    GLRenderer *r=[[GLRenderer alloc] initWithDevice:device];
    if(!r) return 2;
    fprintf(stderr,"Metal: %s\n",device.name.UTF8String);
    bool bench=argc==1;
    if(!bench && argc<5) return 1;
    int w=bench?1920:atoi(argv[1]),h=bench?1080:atoi(argv[2]);
    int frames=bench?330:atoi(argv[3]),preset=bench?0:atoi(argv[4]);
    if(w<=0 || h<=0 || frames<=0 || preset<0 || preset>sf::count+1) return 1;
    sf::Preferences prefs;
    if(argc>6) prefs.color=std::clamp(atoi(argv[6]),0,sf::paletteCount-1);
    if(argc>7) prefs.chaos=std::clamp(atoi(argv[7]),0,100);
    sf::Appearance appearance(prefs);
    auto desc=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatBGRA8Unorm width:w height:h mipmapped:NO];
    desc.usage=MTLTextureUsageRenderTarget;
    desc.storageMode=device.hasUnifiedMemory?MTLStorageModeShared:MTLStorageModeManaged;
    id<MTLTexture> targets[] = {[device newTextureWithDescriptor:desc],[device newTextureWithDescriptor:desc]};
    std::vector<unsigned char> bytes(w*h*4);
    for(int views=1;views<=(bench?2:1);views++) for(int style=preset;style<=(bench?sf::count+1:preset);style++){
        std::vector<double> times;
        for(int n=0;n<frames;n++) @autoreleasepool {
            double total=0;
            for(int screen=0;screen<views;screen++) {
                double t=(argc>5?atof(argv[5]):40)+n*(bench?.7:1./30.);
                auto f=appearance.render(t,screen,float(w)/h);
                // A controlled signal for visual tests, without opening an audio device.
                if(argc>8) {
                    float pulse=std::clamp(float(atof(argv[8])),0.f,1.f);
                    f.sound={.72f*pulse,.43f*pulse,.57f*pulse,pulse};
                }
                sf::Weights a{};
                if(!style) a=sf::automatic(t,screen);
                else if(style>sf::count) {
                    int interval=bench?20:78;
                    int k=(n/interval)%sf::count;
                    float u=sf::ease(double(n%interval)/interval);
                    a[k]=1-u;a[(k+1)%sf::count]=u;
                } else a[style-1]=1;
                sf::setWeights(f,a);
                id<MTLTexture> tex=targets[screen];
                auto b=[r draw:tex drawable:nil frame:f]; [b waitUntilCompleted];
                if(b.error || !b) return 3;
                total+=1000*(b.GPUEndTime-b.GPUStartTime);
                if(!bench) {
                    if(!device.hasUnifiedMemory){
                        id<MTLCommandBuffer> sync=[[device newCommandQueue] commandBuffer];
                        auto blit=[sync blitCommandEncoder];[blit synchronizeResource:tex];[blit endEncoding];
                        [sync commit];[sync waitUntilCompleted];
                    }
                    [tex getBytes:bytes.data() bytesPerRow:4*w fromRegion:MTLRegionMake2D(0,0,w,h) mipmapLevel:0];
                    fwrite(bytes.data(),1,bytes.size(),stdout);
                }
            }
            if(n>=30) times.push_back(total);
        }
        if(bench) {
            std::sort(times.begin(),times.end());
            printf("%d view(s) %s median %.3f ms p95 %.3f ms\n",views,
                style==0?"Auto":style>sf::count?"Transitions":sf::names[style-1].data(),
                times[times.size()/2],times[times.size()*95/100]);
        }
    }
    return 0;
}}
