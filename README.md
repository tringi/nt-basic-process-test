# NT Basic Process Test
*A crude test of launching NT basic process*

## The test

* `basic-process-launcher.exe` launches `basic-process.exe` as a basic process, passes pipe handles over STD I/O and via command-line, and sends some data in
* `basic-process.exe` reads data from the pipes, replies, and constructs return value to indicate success/failure

## Notes

* `basic-process.exe` uses custom entry point to eliminate all dependencies  
  because msvc runtime needs kernel32.dll, and that eventually needs ntdll.dll; and we can't have that  
  but we can link to `libvcruntime.lib` to get memset/memcpy and all those

## References

* https://h4c.team/en/posts/115
* https://blog.himanshuanand.com/2026/12/windows-basic-process-trustedapp/
* https://www.offsitedark.com/research/windows-ntbasic-trustedapp-basic-process

---

Public Domain
