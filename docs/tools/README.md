# Reading Windows' own code

Three small tools for finding out how a Windows DLL works. They only read files.

| Tool | Does |
|---|---|
| `list-symbols.cpp` | Lists the address and name of every symbol of a DLL |
| `disassemble.cpp` | Prints one function with the names of what it calls and uses |
| `find-callers.pl` | Lists the direct calls to a function (not those through a pointer) |

`build.ps1` compiles both programs with Windhawk's compiler. Give it an output folder
outside the repository. The disassembler is a 32-bit program, as Windhawk's
LLVM library is, and finds that library through `LLVM_DLL`.

```powershell
powershell -ExecutionPolicy Bypass -File docs/tools/build.ps1 -OutputDirectory $env:TEMP\tools
$env:LLVM_DLL = '<Windhawk>\Compiler\bin\libLLVM-20.dll'
list-symbols.exe <dll> <folder with its .pdb> | Sort-Object -Unique | Set-Content symbols.txt
disassemble.exe <dll> symbols.txt <address from symbols.txt> [length]
perl find-callers.pl <dll> symbols.txt <address>
```

Windhawk keeps the symbols of the DLLs it hooks in
`%ProgramData%\Windhawk\Engine\Symbols\<name>.pdb\<id>`.
