// Used only by the hosted Windows installer test.
using System;
using System.Diagnostics;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading;

public static class WindowProbe
{
    // The native window functions populate these fields.
#pragma warning disable CS0649
    [StructLayout(LayoutKind.Sequential)]
    struct Rect { public int Left, Top, Right, Bottom; }
#pragma warning restore CS0649

    [DllImport("user32")] static extern IntPtr SetThreadDpiAwarenessContext(IntPtr value);
    [DllImport("user32")] static extern uint GetDpiForWindow(IntPtr window);
    [DllImport("user32", CharSet = CharSet.Unicode)]
    static extern int GetClassName(IntPtr window, StringBuilder name, int length);
    [DllImport("user32")] static extern bool GetClientRect(IntPtr window, out Rect rect);
    [DllImport("user32")] static extern bool GetWindowRect(IntPtr window, out Rect rect);
    [DllImport("user32")] static extern bool SetWindowPos(IntPtr window, IntPtr after,
        int x, int y, int width, int height, uint flags);

    public static void Check(Process app, int width, int height, bool resize)
    {
        var prior = SetThreadDpiAwarenessContext(new IntPtr(-4)); // per-monitor v2
        if (prior == IntPtr.Zero) throw new Exception("Cannot measure in physical pixels");
        try {
            var timer = Stopwatch.StartNew();
            int w = 0, h = 0, stable = 0;
            while (timer.ElapsedMilliseconds < 15000) {
                Thread.Sleep(100);
                app.Refresh();
                if (app.HasExited) throw new Exception("Pagehound exited during the window check");
                var window = app.MainWindowHandle;
                if (window == IntPtr.Zero) continue;
                var name = new StringBuilder(80);
                if (GetClassName(window, name, name.Capacity) == 0 || name.ToString() != "BloodUiWindowClass")
                    continue;
                uint dpi = GetDpiForWindow(window);
                if (dpi == 0 || !GetClientRect(window, out Rect client)) continue;
                double scale = dpi / 96.0;
                if (resize) {
                    // SetWindowPos takes the full frame. Blood saves the client area.
                    if (!GetWindowRect(window, out Rect frame)) throw new Exception("Missing window frame");
                    int dx = frame.Right - frame.Left - client.Right;
                    int dy = frame.Bottom - frame.Top - client.Bottom;
                    const uint flags = 0x0002 | 0x0004 | 0x0010 | 0x4000; // no move, reorder or activation, async
                    if (!SetWindowPos(window, IntPtr.Zero, 0, 0, (int)Math.Round(width * scale) + dx,
                                      (int)Math.Round(height * scale) + dy, flags))
                        throw new Exception("Cannot resize Pagehound");
                    resize = false;
                    continue;
                }
                w = (int)Math.Round(client.Right / scale);
                h = (int)Math.Round(client.Bottom / scale);
                stable = Math.Abs(w - width) <= 1 && Math.Abs(h - height) <= 1 ? stable + 1 : 0;
                if (stable >= 5) return;
            }
            throw new Exception($"Expected {width}x{height}, measured {w}x{h} points");
        } finally {
            SetThreadDpiAwarenessContext(prior);
        }
    }
}
