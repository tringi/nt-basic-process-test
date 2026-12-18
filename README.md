# NT Basic Process Test
*A crude test of launching NT basic process*

## The test

* `basic-process-launcher.exe` launches `basic-process.exe` as a basic process, passes command-line
* `basic-process.exe` waits a second and then returns value including last latter of its command-line

## Notes

* `basic-process.exe` uses custom entry point to eliminate all dependencies  
  *// msvc runtime needs kernel32.dll, and that eventually needs ntdll.dll; we can't have that*

---

Public Domain
