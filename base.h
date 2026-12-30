#include "httplib.h"
#include "json.hpp"
#include "sqlite3.h"
#include <filesystem>
#include <iostream>
#include <fstream>
#ifdef _WIN32
#include <bcrypt.h>
#else
#include <dlfcn.h>
#include <sys/stat.h>
#endif
using namespace std;
using J=nlohmann::json;
