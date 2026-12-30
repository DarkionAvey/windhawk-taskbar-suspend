// Disassembles one function of a DLL with symbol names. See README.md.
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <map>
#include <vector>
#include <fstream>
#include <regex>
typedef void*(*Create)(const char*,void*,int,void*,void*);typedef size_t(*Dis)(void*,uint8_t*,uint64_t,uint64_t,char*,size_t);typedef int(*Opt)(void*,uint64_t);
int main(int c,char**v){ // dll symtxt rva [len]
 HMODULE m=LoadLibraryExA(getenv("LLVM_DLL"),0,LOAD_WITH_ALTERED_SEARCH_PATH);
 if(!m){printf("load %lu\n",GetLastError());return 1;}
 for(auto n:{"LLVMInitializeX86TargetInfo","LLVMInitializeX86Target","LLVMInitializeX86TargetMC","LLVMInitializeX86Disassembler"}){((void(*)())GetProcAddress(m,n))();}
 void*d=((Create)GetProcAddress(m,"LLVMCreateDisasm"))("x86_64-pc-windows-msvc",0,0,0,0);((Opt)GetProcAddress(m,"LLVMSetDisasmOptions"))(d,4|2);
 auto f=(Dis)GetProcAddress(m,"LLVMDisasmInstruction");
 std::map<uint64_t,std::string>s;std::ifstream i(v[2]);std::string l;while(std::getline(i,l)){uint64_t a=strtoull(l.c_str(),0,16);auto&x=s[a];if(x.empty()||x[0]=='[')x=l.substr(9);}
 FILE*fp=fopen(v[1],"rb");fseek(fp,0,2);long z=ftell(fp);rewind(fp);std::vector<uint8_t>b(z);fread(b.data(),1,z,fp);
 auto nt=(IMAGE_NT_HEADERS64*)(b.data()+((IMAGE_DOS_HEADER*)b.data())->e_lfanew);auto sec=(IMAGE_SECTION_HEADER*)((char*)&nt->OptionalHeader+nt->FileHeader.SizeOfOptionalHeader);
 auto P=[&](uint64_t r)->uint8_t*{for(int k=0;k<nt->FileHeader.NumberOfSections;k++)if(r>=sec[k].VirtualAddress&&r<sec[k].VirtualAddress+sec[k].SizeOfRawData)return b.data()+r-sec[k].VirtualAddress+sec[k].PointerToRawData;return 0;};
 uint64_t r=strtoull(v[3],0,16);auto n=s.upper_bound(r);uint64_t e=c>4?r+strtoull(v[4],0,16):n->first;
 if(c>5){for(;r<e;r+=8){uint64_t q=*(uint64_t*)P(r);uint64_t o=q-nt->OptionalHeader.ImageBase;printf("%llx: %llx %s\n",r,q,s.count(o)?s[o].substr(0,230).c_str():"");}return 0;}
 printf("== %s\n",s[r].c_str());
 while(r<e){char o[512];uint8_t*p=P(r);size_t k=f(d,p,16,r,o,512);if(!k){printf("%llx bad\n",r);r++;continue;}
  uint64_t t=0;std::string x=o; if((p[0]==0xe8||p[0]==0xe9)&&k==5)t=r+5+*(int*)(p+1);else{ size_t q=x.find("[rip"); if(q!=x.npos){long long v2=strtoll(x.c_str()+q+4+(x[q+4]==' '?1:0),0,0); std::string y=x.substr(q+4);std::string w;for(char ch:y)if(ch!=' ')w+=ch;v2=strtoll(w.c_str(),0,0);t=r+k+v2;}}
  printf("%llx %s",r,o); if(t){printf("   ; %llx ",t);if(s.count(t))printf("%s",s[t].substr(0,260).c_str());else{uint8_t*g=P(t);if(g&&g[1]==0&&g[0]>31&&g[0]<127&&g[2]>31&&g[3]==0){printf("L\"");for(int k=0;k<90&&g[k];k+=2)putchar(g[k]);printf("\"");}}}
  puts("");r+=k;}
}
