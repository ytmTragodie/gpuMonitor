#include <csignal>
#include "gpu.h"
#include "monitor.h"
string token(){
    unsigned char buf[24];
#ifdef _WIN32
    if(BCryptGenRandom(nullptr,buf,sizeof buf,BCRYPT_USE_SYSTEM_PREFERRED_RNG))throw runtime_error("RNG failed");
#else
    if(!ifstream("/dev/urandom",ios::binary).read((char*)buf,sizeof buf))throw runtime_error("RNG failed");
#endif
    string out;
    for(auto b:buf){out+="0123456789abcdef"[b>>4];out+="0123456789abcdef"[b&15];}
    return out;
}
int main(int argc,char** argv) try {
    string mode=argc>1?argv[1]:"";
    bool demo=mode=="--demo";
    Nvml nv;
    if(mode=="--probe"){
        for(auto& c:nv.read())cout<<c.json().dump()<<endl;
        return 0;
    }
    if(mode=="--test"){
        Monitor m(true);
        auto v=simulate(0);
        m.sample(v,100);m.sample(v,103);
        if(m.cards.size()!=4||m.cards[0].since!=100)return 1;
        v[0].load=0;v[0].used=100;v[0].processes=0;m.sample(v,106);
        if(m.cards[0].since!=106||m.cards[1].since!=100)return 2;
        m.sample(v,130);
        if(m.cards[1].since!=130||m.snapshot(0,true)["history"].size()!=9)return 3;
        m.configure({{"load",20},{"memory",3072},{"strict",false},{"interval",15}},false);
        v[0].load=4;v[0].used=1211;v[0].processes=30;m.sample(v,145);
        if(m.cards[0].state!="idle")return 4;
        v[0].used=4096;m.sample(v,160);
        if(m.cards[0].state!="held")return 5;
        m.sample(v,700000);
        if(m.sql("SELECT * FROM samples WHERE t<90000").size()||m.sql("SELECT * FROM spans WHERE end<90000").size())return 6;
        cout<<"OK"<<endl;return 0;
    }
    auto page=filesystem::absolute(argv[0]).parent_path()/"index.html";
    if(!filesystem::exists(page))page=filesystem::absolute("index.html");
#ifdef _WIN32
    auto dir=filesystem::path(envstr("LOCALAPPDATA"))/"GPUMonitor";
#else
    umask(0077);signal(SIGPIPE,SIG_IGN);
    auto dir=filesystem::path(envstr("HOME"))/".gpumonitor";
#endif
    filesystem::create_directories(dir);filesystem::current_path(dir);
    Monitor m(demo);
    string key=token();
    int port=demo?8766:8765;
    httplib::Server web;
    web.new_task_queue=[] {return new httplib::ThreadPool(4);};
    web.set_payload_max_length(4096);
    web.set_default_headers({{"Cache-Control","no-store"},{"X-Frame-Options","DENY"},{"Referrer-Policy","no-referrer"}});
    web.set_pre_routing_handler([&](const auto& req,auto& res){
        if(!regex_match(req.get_header_value("Host"),regex("(localhost|127\\.0\\.0\\.1)(:[0-9]+)?"))||
            (req.path!="/"&&req.get_header_value("Authorization")!="Bearer "+key)){
            res.status=403;return httplib::Server::HandlerResponse::Handled;
        }
        return httplib::Server::HandlerResponse::Unhandled;
    });
    web.Get("/",[&](const auto&,auto& res){
        ifstream input(page,ios::binary);
        if(!input){res.status=404;return;}
        res.set_content(string(istreambuf_iterator<char>(input),{}),"text/html; charset=utf-8");
    });
    web.Get("/api",[&](const auto& req,auto& res){
        res.set_content(m.snapshot(time(nullptr)-7*86400,req.has_param("history")).dump(),"application/json");
    });
    web.Get("/trend",[&](const auto& req,auto& res){
        int hours=req.get_param_value("h")=="168"?168:req.get_param_value("h")=="24"?24:1;
        int step=hours==1?60:hours==24?300:1800;
        J points=J::array();
        lock_guard<mutex> lock(m.guard);
        string bucket="t/"+to_string(step)+"*"+to_string(step);
        for(const auto& r:m.sql("SELECT id,"+bucket+",sum(total)*1.0/sum(n),max(peak) FROM samples WHERE t>="+
                to_string(m.last-hours*3600)+" GROUP BY id,2 ORDER BY 2"))
            points.push_back({r[0],stoll(r[1]),stod(r[2]),stoi(r[3])});
        res.set_content(J{{"step",step},{"points",points}}.dump(),"application/json");
    });
    web.Post("/rules",[&](const auto& req,auto& res){
        try{
            lock_guard<mutex> lock(m.guard);
            m.configure(J::parse(req.body),true);
            res.set_content("{}","application/json");
        }catch(...){res.status=400;}
    });
#ifdef _WIN32
    web.Post("/mail163",[&](const auto& req,auto& res){
        lock_guard<mutex> lock(m.guard);
        if(demo||m.sending||m.armed){res.status=409;return;}
        J v=J::parse(req.body);
        Mail mail;
        mail.server="smtp.163.com";mail.from=v.at("address");mail.to=mail.from;mail.password=v.at("code");
        if(!mail.configured()||!regex_match(mail.from,regex("[a-zA-Z0-9._+%-]+@163[.]com"))||
            !regex_match(mail.password,regex("[a-zA-Z0-9]{8,64}"))){res.status=400;return;}
        if(!mail.save163()){res.status=500;return;}
        m.mail=mail;m.status="off";res.set_content("{}","application/json");
    });
#endif
    web.Post("/alert",[&](const auto& req,auto& res){
        J cfg=J::parse(req.body,nullptr,false);
        if(!cfg.is_object()){res.status=400;return;}
        if(cfg.value("test",false)){
            {lock_guard<mutex> lock(m.guard);if(!m.mail.configured()||demo||m.sending){res.status=400;return;}}
            m.deliver(true);
        }else{
            lock_guard<mutex> lock(m.guard);
            bool on=cfg.at("armed");
            int s=cfg.at("seconds"),mb=cfg.at("mib"),n=cfg.at("quantity");
            if(m.sending||s<3||s>86400||mb<0||mb>1000000||n<1||n>64||
               (on&&(demo||!m.mail.configured()))){res.status=400;return;}
            m.seconds=s;m.mib=mb;m.quantity=n;m.armed=on;m.attempts=0;m.nextTry=0;
            m.status=on?"waiting":"off";m.save();
        }
        res.set_content("{}","application/json");
    });
    if(!web.bind_to_port("127.0.0.1",port))throw runtime_error("Port busy");
    auto now=time(nullptr);
    if(demo)for(auto t=now-7*86400;t<now;t+=15)m.sample(simulate(t),t);
    m.sample(demo?simulate(now):nv.read(),now);
    cout<<"http://127.0.0.1:"<<port<<"/#"<<key<<endl;
    atomic<bool> run{true};
    thread collector([&]{while(run){
        this_thread::sleep_for(chrono::seconds(m.interval.load()));
        auto t=time(nullptr);m.sample(demo?simulate(t):nv.read(),t);
    }});
    thread mailer([&]{while(run){m.deliver();this_thread::sleep_for(chrono::seconds(2));}});
    web.listen_after_bind();run=false;collector.join();mailer.join();
    return 0;
}catch(const exception& e){cerr<<e.what()<<endl;return 1;}
