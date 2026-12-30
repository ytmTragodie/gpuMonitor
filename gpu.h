struct Card {
    string id,name,state="unknown";
    int index=0, load=-1, used=-1,total=-1,temp=-1,power=-1,processes=-1;
    long long since=0;
    void classify(){
        if(load<0||used<0) state="unknown";
        else if(load>=5) state="busy";
        else if(used>=500||processes>0) state="held";
        else state=processes==0?"idle":"unknown";
    }
    J json() const {
        return {{"index",index},{"id",id},{"name",name},{"state",state},{"load",load},
            {"used",used},{"total",total},{"temp",temp},{"power",power},
            {"processes",processes},{"since",since}};
    }
};
class Nvml {
#ifdef _WIN32
    HMODULE lib=LoadLibraryExA("nvml.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
    void* symbol(const char* name){return lib?(void*)GetProcAddress(lib,name):nullptr;}
#else
    void* lib=dlopen("libnvidia-ml.so.1", RTLD_NOW);
    void* symbol(const char* name){return lib?dlsym(lib,name):nullptr;}
#endif
    template<class... A> int call(const char* name,A... args){
        auto fn=reinterpret_cast<int(*)(A...)>(symbol(name));
        return fn?fn(args...):-1;
    }
    bool ready=false;
public:
    vector<Card> read(){
        vector<Card> cards;
        if(!ready) ready=call("nvmlInit_v2")==0;
        unsigned n=0;
        if(!ready||call("nvmlDeviceGetCount_v2",&n)) return cards;
        for(unsigned i=0;i<n;++i){
            void* d=nullptr;
            char id[128]={},name[128]={};
            if(call("nvmlDeviceGetHandleByIndex_v2",i,&d)||call("nvmlDeviceGetUUID",d,id,128u)) continue;
            call("nvmlDeviceGetName",d,name,128u);
            Card c{id,name}; c.index=i;
            struct {unsigned gpu,mem;} util{};
            struct {unsigned long long total,free,used;} mem{};
            unsigned t=0,w=0,count=0;
            if(!call("nvmlDeviceGetUtilizationRates",d,&util)) c.load=util.gpu;
            if(!call("nvmlDeviceGetMemoryInfo",d,&mem)){
                c.used=mem.used>>20; c.total=mem.total>>20;
            }
            if(!call("nvmlDeviceGetTemperature",d,0u,&t)) c.temp=t;
            if(!call("nvmlDeviceGetPowerUsage",d,&w)) c.power=w/1000;
            for(auto fn:{"nvmlDeviceGetComputeRunningProcesses_v3","nvmlDeviceGetComputeRunningProcesses_v2","nvmlDeviceGetComputeRunningProcesses"}){
                int r=call(fn,d,&count,(void*)nullptr);
                if(!r||r==7){c.processes=count;break;}
            }
            c.classify(); cards.push_back(c);
        }
        return cards;
    }
    ~Nvml(){if(ready) call("nvmlShutdown");}
};
vector<Card> simulate(long long now){
    vector<Card> cards;
    for(int i=0;i<4;i++){
        Card c{"demo"+to_string(i),"NVIDIA RTX 4090 · DEMO"};
        c.index=i;c.total=24576;
        bool busy=(now/(900+300*i)+i)%3==0;
        c.load=busy?84+now%14:0;
        c.processes=busy||i==2;
        c.used=busy?21333:i==2?12000:124;
        c.temp=busy?72:35;c.power=busy?325:18;
        c.classify();cards.push_back(c);
    }
    return cards;
}
