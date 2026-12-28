// The serial ports of this PC for a test page: ws://localhost:PORT/COM5, bytes both ways, nothing kept, nothing printed.
//   Bridge.exe PORT MINUTES      only pages of this PC are taken, and it ends by itself after the minutes
// Built with the compiler every Windows has: %WINDIR%\Microsoft.NET\Framework64\v4.0.30319\csc.exe /nologo Bridge.cs
using System;
using System.IO.Ports;
using System.Net;
using System.Net.WebSockets;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;
using System.Threading.Tasks;

static class Bridge
{
    static int Main(string[] a)
    {
        if (a.Length < 2) { Console.WriteLine("Bridge.exe PORT MINUTES"); return 2; }
        HttpListener l = new HttpListener();
        l.Prefixes.Add("http://localhost:" + int.Parse(a[0]) + "/");
        l.Start();
        Timer end = new Timer(delegate { Environment.Exit(0); }, null, int.Parse(a[1]) * 60000, Timeout.Infinite);
        Console.WriteLine("bridge up");
        while (true)
        {
            HttpListenerContext c = l.GetContext();
            string from = c.Request.Headers["Origin"] ?? "";
            string name = c.Request.Url.AbsolutePath.Trim('/');
            bool mine = from.StartsWith("http://localhost:") || from.StartsWith("http://127.0.0.1:");
            if (!c.Request.IsWebSocketRequest || !mine || !Regex.IsMatch(name, "^COM\\d+$"))
            {
                c.Response.StatusCode = 403;
                c.Response.Close();
                continue;
            }
            Task.Run(() => One(c, name));
        }
    }

    static async Task One(HttpListenerContext c, string name)
    {
        WebSocket ws = (await c.AcceptWebSocketAsync(null)).WebSocket;
        SerialPort p = new SerialPort(name, 115200);
        p.DtrEnable = false;                           // both off: opening it does not start the board again
        p.RtsEnable = false;
        p.ReadBufferSize = 65536;
        p.WriteTimeout = 2000;
        string why = "closed by the page";
        try { p.Open(); } catch (Exception e) { why = e.GetType().Name; }
        if (!p.IsOpen)
        {
            Console.WriteLine(name + " did not open: " + why);
            await ws.CloseAsync((WebSocketCloseStatus)4001, "did not open", CancellationToken.None);
            return;
        }
        await ws.SendAsync(new ArraySegment<byte>(Encoding.ASCII.GetBytes("open")), WebSocketMessageType.Text, true, CancellationToken.None);
        CancellationTokenSource stop = new CancellationTokenSource();
        Task read = Task.Run(async () =>
        {
            byte[] b = new byte[4096];
            try
            {
                while (!stop.IsCancellationRequested)
                {
                    int n = p.BytesToRead;
                    if (n == 0) { await Task.Delay(4); continue; }
                    n = p.Read(b, 0, Math.Min(n, b.Length));
                    await ws.SendAsync(new ArraySegment<byte>(b, 0, n), WebSocketMessageType.Binary, true, CancellationToken.None);
                }
            }
            catch (Exception e) { why = "the cable: " + e.GetType().Name; try { ws.Abort(); } catch { } }
        });
        byte[] r = new byte[8192];
        try
        {
            while (ws.State == WebSocketState.Open)
            {
                WebSocketReceiveResult m = await ws.ReceiveAsync(new ArraySegment<byte>(r), CancellationToken.None);
                if (m.MessageType == WebSocketMessageType.Close) { break; }
                if (m.MessageType == WebSocketMessageType.Binary) { p.Write(r, 0, m.Count); }
            }
        }
        catch (Exception e) { if (why == "closed by the page") { why = "the page: " + e.GetType().Name; } }
        stop.Cancel();
        await read;
        try { p.Close(); } catch { }
        try { await ws.CloseAsync(WebSocketCloseStatus.NormalClosure, "", CancellationToken.None); } catch { }
        Console.WriteLine(name + ": " + why);
    }
}
