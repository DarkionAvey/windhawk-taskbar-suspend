// Lists the address and name of every symbol of a DLL. See README.md.
#include <windows.h>
#include <dbghelp.h>
#include <stdio.h>
BOOL CALLBACK cb(PSYMBOL_INFO s, ULONG, PVOID b){char u[8192]; if(!UnDecorateSymbolName(s->Name,u,sizeof u,UNDNAME_COMPLETE))strcpy(u,s->Name); printf("%08llx %s\n",s->Address-(DWORD64)b,u);return TRUE;}
int main(int c,char**v){HANDLE p=GetCurrentProcess();SymSetOptions(SYMOPT_DEBUG);SymInitialize(p,v[2],FALSE);SymSetOptions(0);DWORD64 b=SymLoadModuleEx(p,0,v[1],0,0x10000000,0,0,0);SymEnumSymbols(p,b,"*",cb,(PVOID)b);}
