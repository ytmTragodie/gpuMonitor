string envstr(const char* k){auto p=getenv(k);return p?p:"";}
struct Mail {
#ifdef _WIN32
    bool save163(){
        string plain=from+"\n"+password;
        DATA_BLOB in{(DWORD)plain.size(),(BYTE*)plain.data()},out{};
        if(!CryptProtectData(&in,nullptr,nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&out))return false;
        ofstream f("163.tmp",ios::binary);
        f.write((char*)out.pbData,out.cbData); f.close(); LocalFree(out.pbData);
        return f&&MoveFileExA("163.tmp","163.dpapi",MOVEFILE_REPLACE_EXISTING);
    }
    void load163(){
        ifstream f("163.dpapi",ios::binary);
        if(!f)return;
        string bytes(istreambuf_iterator<char>(f),{});
        DATA_BLOB in{(DWORD)bytes.size(),(BYTE*)bytes.data()},out{};
        if(!CryptUnprotectData(&in,nullptr,nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&out))return;
        istringstream data(string((char*)out.pbData,out.cbData));LocalFree(out.pbData);
        server="smtp.163.com";getline(data,from);getline(data,password);to=from;
    }
#endif
    string server=envstr("GPU_SMTP"),from=envstr("GPU_FROM"),to=envstr("GPU_TO"),password=envstr("GPU_PASSWORD");
    bool configured() const {
        static const regex addr("[a-zA-Z0-9._+%-]+@[a-zA-Z0-9.-]+");
        return regex_match(from,addr)&&regex_match(to,addr)&&
            regex_match(server,regex("[a-zA-Z0-9.-]+"))&&!password.empty()&&
            password.find_first_of("\r\n\"\\")==string::npos;
    }
    bool send(string title,string body) const {
        if(!configured())return false;
        ofstream file("message.tmp",ios::binary);
        file<<"From: GPU Monitor <"<<from<<">\r\nTo: "<<to<<"\r\nSubject: GPU Monitor | "
            <<title<<"\r\nContent-Type: text/plain; charset=UTF-8\r\n\r\n"<<body<<"\r\n";
        file.close();
        if(!file)return false;
        string cfg="url = \"smtps://"+server+":465\"\nuser = \""+from+":"+password+
            "\"\nmail-from = \""+from+"\"\nmail-rcpt = \""+to+"\"\nupload-file = \"message.tmp\"\n";
#ifdef _WIN32
        FILE* pipe=_popen("%SystemRoot%\\System32\\curl.exe -q -s --max-time 20 -K -","wb");
#else
        FILE* pipe=popen("/usr/bin/curl -q -s --max-time 20 -K -","w");
#endif
        int result=-1;
        if(pipe){
            fwrite(cfg.data(),1,cfg.size(),pipe);
#ifdef _WIN32
            result=_pclose(pipe);
#else
            result=pclose(pipe);
#endif
        }
        remove("message.tmp");
        return result==0;
    }
};
struct Monitor {
    mutex guard;
    sqlite3* db=nullptr;
    vector<Card> cards;
    long long last=0,cleaned=0,nextTry=0;
    int seconds=300,mib=0,quantity=1,attempts=0;
    atomic<int> interval{15};
    bool resetTimer=false;
#ifdef _WIN32
    int threshold=20,limit=3072;
    bool strict=false;
#else
    int threshold=5,limit=500;
    bool strict=true;
#endif
    J rules(){return {{"load",threshold},{"memory",limit},{"strict",strict},{"interval",interval.load()}};}
    void configure(const J& v,bool persist){
        int l=v.at("load"),mem=v.at("memory"),step=v.at("interval");
        bool check=v.at("strict");
        if(l<1||l>100||mem<1||mem>1000000||step<10||step>60)throw runtime_error("Invalid config.json");
        if(persist&&!demo){
            ofstream f("config.tmp");f<<v.dump(2)<<endl;f.close();
            if(!f)throw runtime_error("Config write failed");
            filesystem::rename("config.tmp","config.json");
        }
        if(l!=threshold||mem!=limit||strict!=check)resetTimer=true;
        threshold=l;limit=mem;strict=check;interval=step;
    }
    bool armed=false,sending=false,demo;
    string status="off";
    Mail mail;
    using Row=vector<string>;
    vector<Row> sql(const string& query){
        vector<Row> out;
        auto cb=[](void* ptr,int n,char** data,char**)->int{
            static_cast<vector<Row>*>(ptr)->emplace_back(data,data+n);return 0;
        };
        if(sqlite3_exec(db,query.c_str(),cb,&out,nullptr))throw runtime_error(sqlite3_errmsg(db));
        return out;
    }
    Monitor(bool demo):demo(demo){
        if(!demo){
            ifstream cfg("config.json");
            if(cfg)configure(J::parse(cfg),false);
            else configure(rules(),true);
#ifdef _WIN32
            mail.load163();
#endif
        }
        if(sqlite3_open(demo?":memory:":"history.db",&db)) throw runtime_error("SQLite open failed");
        sql("CREATE TABLE IF NOT EXISTS spans(id TEXT,start INTEGER,end INTEGER,state TEXT,PRIMARY KEY(id,start));"
            "CREATE TABLE IF NOT EXISTS alert(seconds INTEGER,mib INTEGER,qty INTEGER,armed INTEGER);"
            "CREATE TABLE IF NOT EXISTS samples(id TEXT,t INTEGER,total INTEGER,n INTEGER,peak INTEGER,PRIMARY KEY(id,t)) WITHOUT ROWID;");
        for(auto& r:sql("SELECT * FROM alert")){
            seconds=stoi(r[0]);mib=stoi(r[1]);quantity=stoi(r[2]);armed=stoi(r[3]);
            status=armed?"waiting":"off";
        }
    }
    ~Monitor(){sqlite3_close(db);}
    void save(){
        sql("BEGIN;DELETE FROM alert;INSERT INTO alert VALUES("+to_string(seconds)+","+to_string(mib)+","+
            to_string(quantity)+","+to_string(armed)+");COMMIT;");
    }
    void sample(vector<Card> incoming,long long now){
        lock_guard<mutex> lock(guard);
        string query="BEGIN;";
        if(!cleaned||now-cleaned>=900){
            string cutoff=to_string(now-7*86400);
            query+="DELETE FROM spans WHERE end<"+cutoff+";DELETE FROM samples WHERE t<"+cutoff+";";
            cleaned=now;
        }
        for(auto& c:incoming){
            c.since=now;
            if(c.id.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-")!=string::npos)
                throw runtime_error("Invalid GPU UUID");
            if(c.load<0||c.used<0)c.state="unknown";
            else if(c.load>=threshold)c.state="busy";
            else if(c.used>=limit||(strict&&c.processes>0))c.state="held";
            else c.state=(strict&&c.processes<0)?"unknown":"idle";
            if(!resetTimer&&last&&now>=last&&now-last<=interval+6)
                for(auto& old:cards)if(old.id==c.id){
                    if(old.state==c.state)c.since=old.since;
                    else query+="UPDATE spans SET end="+to_string(now)+" WHERE id='"+c.id+"' AND start="+to_string(old.since)+";";
                }
            if(c.load>=0){
                string load=to_string(c.load);
                query+="INSERT INTO samples VALUES('"+c.id+"',"+to_string(now/60*60)+","+load+",1,"+load+
                    ") ON CONFLICT(id,t) DO UPDATE SET total=total+excluded.total,n=n+1,peak=max(peak,excluded.peak);";
            }
            query+="INSERT OR REPLACE INTO spans VALUES('"+c.id+"',"+to_string(c.since)+","+
                to_string(now)+",'"+c.state+"');";
        }
        sql(query+"COMMIT;");
        cards=move(incoming);last=now;resetTimer=false;
    }
    J snapshot(long long from,bool history){
        lock_guard<mutex> lock(guard);
        J data=J::array(),rows=J::array();
        for(auto& c:cards)data.push_back(c.json());
        if(history)for(auto& r:sql("SELECT * FROM spans WHERE end>="+to_string(from)+" ORDER BY start"))
            rows.push_back({r[0],stoll(r[1]),stoll(r[2]),r[3]});
        return {{"cards",data},{"history",rows},{"rules",rules()},{"now",last},{"demo",demo},{"armed",armed},
                {"seconds",seconds},{"mib",mib},{"quantity",quantity},{"status",status},
                {"configured",!demo&&mail.configured()}};
    }
    void deliver(bool test=false){
        unique_lock<mutex> lock(guard);
        if(sending||demo||!mail.configured())return;
        string body;
        if(!test){
            if(resetTimer||!armed||time(nullptr)<nextTry||time(nullptr)-last>interval+6)return;
            int matches=0;
            for(auto& c:cards)if(c.state=="idle"&&last-c.since>=seconds&&c.total-c.used>=mib){
                matches++;
                body+="GPU "+to_string(c.index)+" "+c.name+" | idle "+to_string(last-c.since)+
                    " s | free "+to_string(c.total-c.used)+" MiB\r\n";
            }
            if(matches<quantity)return;
        }
        sending=true;status="sending";lock.unlock();
        bool ok=mail.send(test?"Test":"GPU available",test?"Test notification":body);
        lock.lock();sending=false;
        status=ok?(test?"tested":"sent"):"failed";
        if(!test){
            if(ok||++attempts>=3){armed=false;save();}
            else nextTry=time(nullptr)+60;
        }
    }
};
