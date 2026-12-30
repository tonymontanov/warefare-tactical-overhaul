// Проверка рабочей копии, включая скрытые файлы и сценарии без расширения.
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>
#include <string>
namespace fs=std::filesystem;
using namespace std;
string lower(string s){
    for(char& c:s)if(c>='A'&&c<='Z')c+='a'-'A';
    return s;
}
bool suspicious(const string& s){
    for(auto marker:{"py" "thon","py" "_initialize","py" "run_","py" "import_","py" "bind11",
                     "pip" " install","pip" "3 install","py" " -3","py" " -b ","." "pyw","." "pyc",
                     "from " "pathlib import","if __name__ " "==","import " "numpy","import " "sys",
                     "import " "os\n","import " "os\r","from " "pil import"})
        if(s.find(marker)!=string::npos)return true;
    for(size_t p=0;(p=s.find("." "py",p))!=string::npos;p+=3)
        if(p+3==s.size()||!isalnum((unsigned char)s[p+3]))return true;
    return false;
}
bool forbidden(const fs::directory_entry& entry){
    const auto& path=entry.path();
    auto name=lower(path.filename().u8string()),ext=lower(path.extension().u8string());
    static const set<string> names={"__pycache__",".venv",".pytest_cache",".mypy_cache","pipfile",
        "pipfile.lock","pyproject.toml","pyvenv.cfg","requirements.txt","poetry.lock","uv.lock"};
    static const set<string> types={"." "py","." "pyi","." "pyw","." "pyc","." "pyd","." "pyo","." "pyz","." "pyx",".pxd",".ipynb",".whl"};
    if(names.count(name)||types.count(ext)||name.find("py" "thon")==0)return true;
    if(!entry.is_regular_file()||ext==".md"||ext==".license")return false;
    ifstream in(path,ios::binary);
    if(!in)throw runtime_error("cannot read "+path.u8string());
    char buf[16384];
    string tail;
    do{
        in.read(buf,sizeof buf);
        string chunk(buf,in.gcount());
        // PDF streams can contain accidental source markers in encoded image data.
        if(tail.empty() && ext==".pdf" && chunk.rfind("%PDF-",0)==0)return false;
        if(chunk.find('\0')!=string::npos){
            if(tail.empty()&&chunk.size()>=2&&((unsigned char)chunk[0]==255||(unsigned char)chunk[0]==254)){
                chunk.erase(remove(chunk.begin(),chunk.end(),'\0'),chunk.end());
            }else break;
        }
        auto s=tail+lower(chunk);
        if(suspicious(s))return true;
        tail=s.substr(s.size()>64?s.size()-64:0);
    }while(in);
    if(in.bad())throw runtime_error("read failed "+path.u8string());
    return false;
}
int main()try{
    if(!suspicious("py" "thon.exe")||!suspicious("tools/a." "py")||suspicious("copy file"))return 2;
    int count=0;
    for(fs::recursive_directory_iterator it("."),end;it!=end;++it){
        if(it->path().filename()==".git"||it->is_symlink()){it.disable_recursion_pending();continue;}
        if(forbidden(*it)){cerr<<"Unexpected dependency: "<<it->path().u8string()<<'\n';++count;}
    }
    cout<<"Source audit: "<<count<<" violations\n";
    return count!=0;
}catch(const exception& e){cerr<<e.what()<<'\n';return 2;}
