param([string]$exe,[string]$kat,[string]$arg,[int]$sek)
Add-Type @"
using System; using System.Runtime.InteropServices; using System.Text;
public class D {
 [DllImport("user32.dll",CharSet=CharSet.Unicode,SetLastError=true)] public static extern IntPtr CreateDesktopW(string n,IntPtr a,IntPtr b,int f,uint acc,IntPtr s);
 [StructLayout(LayoutKind.Sequential,CharSet=CharSet.Unicode)] public struct SI { public int cb; public string r,desk,title; public int x,y,xs,ys,xc,yc,fill,flags; public short show,cb2; public IntPtr r2,i,o,e; }
 [StructLayout(LayoutKind.Sequential)] public struct PI { public IntPtr p,t; public int pid,tid; }
 [DllImport("kernel32.dll",CharSet=CharSet.Unicode,SetLastError=true)] public static extern bool CreateProcessW(string app,StringBuilder cmd,IntPtr a,IntPtr b,bool inh,uint fl,IntPtr env,string dir,ref SI si,out PI pi);
 public static int Run(string exe,string arg,string dir){ var h=CreateDesktopW("gothic_test",IntPtr.Zero,IntPtr.Zero,0,0x10000000,IntPtr.Zero); if(h==IntPtr.Zero) return -1; var si=new SI(); si.cb=Marshal.SizeOf(typeof(SI)); si.desk="gothic_test"; PI pi; if(!CreateProcessW(exe,new StringBuilder("\""+exe+"\" "+arg),IntPtr.Zero,IntPtr.Zero,false,0x4000,IntPtr.Zero,dir,ref si,out pi)) return -2; return pi.pid; }
}
"@
$id=[D]::Run($exe,$arg,$kat); "pid $id"; if($id -gt 0){ $p=Get-Process -Id $id -ErrorAction SilentlyContinue; if($p){ if(!$p.WaitForExit($sek*1000)){ Stop-Process -Id $id; 'przerwany po czasie' } else { 'koniec' } } }
