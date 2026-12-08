// FakePiAware: a receiver's aircraft.json on this computer, for MY PIAWARE (firmware/main/piaware.c) without a PiAware.
// it answers as PiAware's dump1090-fa does at port 8080, /data/aircraft.json: the same names, "now" in seconds with a
// fraction, "ground" for a plane on the ground, a TIS-B address with a "~". every plane is made up, flying round the
// point given, and one is far out, past what the board keeps. the board on the same network finds it by itself.
//
//   dotnet run -- LAT LON [PORT]
//
// Windows asks once whether to let the network in: the board is another machine, so it must be let in.

using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Net;
using System.Net.Sockets;
using System.Text;
using System.Threading;

namespace FakePiAware
{
    internal sealed class Plane
    {
        public string Hex = "";
        public string Flight = "";
        public string Category = "A3";
        public double Lat;
        public double Lon;
        public double Track;              // degrees, where it flies
        public double Knots;
        public int Feet;                  // 0: on the ground
        public int Climb;                 // feet a minute
        public string Squawk = "1000";
    }

    internal static class Program
    {
        private static readonly object Gate = new object();
        private static readonly List<Plane> Planes = new List<Plane>();
        private static long _messages;

        private static int Main(string[] args)
        {
            if (args.Length < 2)
            {
                Console.WriteLine("dotnet run -- LAT LON [PORT]   (the board's home, so the planes are round it)");
                return 1;
            }
            double lat = double.Parse(args[0], CultureInfo.InvariantCulture);
            double lon = double.Parse(args[1], CultureInfo.InvariantCulture);
            int port = args.Length > 2 ? int.Parse(args[2], CultureInfo.InvariantCulture) : 8080;
            MakePlanes(lat, lon);

            Thread fly = new Thread(Fly);
            fly.IsBackground = true;
            fly.Start();

            TcpListener listener = new TcpListener(IPAddress.Any, port);
            listener.Start();
            Console.WriteLine("FakePiAware: " + Planes.Count + " made-up planes at :" + port + "/data/aircraft.json, Ctrl+C stops");
            while (true)
            {
                TcpClient client = listener.AcceptTcpClient();
                Thread t = new Thread(() => Serve(client));
                t.IsBackground = true;
                t.Start();
            }
        }

        // a point so far east and north of another, in km
        private static void Offset(double lat, double lon, double eastKm, double northKm, out double outLat, out double outLon)
        {
            outLat = lat + northKm / 110.574;
            outLon = lon + eastKm / (111.320 * Math.Cos(lat * Math.PI / 180.0));
        }

        private static void Add(double lat, double lon, string hex, string flight, double eastKm, double northKm,
                                double track, double knots, int feet, int climb, string squawk, string category)
        {
            Plane p = new Plane();
            p.Hex = hex;
            p.Flight = flight;
            Offset(lat, lon, eastKm, northKm, out p.Lat, out p.Lon);
            p.Track = track;
            p.Knots = knots;
            p.Feet = feet;
            p.Climb = climb;
            p.Squawk = squawk;
            p.Category = category;
            Planes.Add(p);
        }

        private static void MakePlanes(double lat, double lon)
        {
            // callsigns of no airline: the board says the airline from the first three letters, these name none
            Add(lat, lon, "a0f001", "FAKE101", -30, 10, 90, 430, 35000, 0, "1000", "A3");
            Add(lat, lon, "a0f002", "FAKE202", 20, -25, 340, 380, 28000, -800, "1000", "A3");
            Add(lat, lon, "a0f003", "FAKE303", 5, 5, 200, 160, 3500, -700, "1000", "A1");
            Add(lat, lon, "a0f004", "FAKE404", -12, -8, 45, 250, 11000, 1500, "1000", "A3");
            Add(lat, lon, "a0f005", "FAKE505", 60, 40, 250, 450, 39000, 0, "1000", "A5");
            Add(lat, lon, "a0f006", "FAKE606", -70, -50, 60, 420, 33000, 0, "1000", "A3");
            Add(lat, lon, "a0f007", "FAKE707", 2, -3, 0, 0, 0, 0, "1000", "A3");            // parked: "ground"
            Add(lat, lon, "a0f008", "FAKE808", 15, 30, 170, 90, 1200, 0, "1200", "A7");     // a helicopter
            Add(lat, lon, "a0f009", "FAKE909", -40, 35, 120, 440, 37000, 0, "7700", "A3");  // an emergency: the LED goes red
            Add(lat, lon, "~1f0010", "", 8, -14, 300, 120, 2500, 0, "1200", "A1");          // TIS-B: not an ICAO address
            Add(lat, lon, "a0f011", "FAKE111", 600, 0, 270, 460, 38000, 0, "1000", "A3");   // 600 km out: left out
        }

        // each plane flown on once a second, round the point when it would leave it
        private static void Fly()
        {
            while (true)
            {
                Thread.Sleep(1000);
                lock (Gate)
                {
                    foreach (Plane p in Planes)
                    {
                        if (p.Knots <= 0)
                        {
                            continue;
                        }
                        double km = p.Knots * 1.852 / 3600.0;
                        double east = km * Math.Sin(p.Track * Math.PI / 180.0);
                        double north = km * Math.Cos(p.Track * Math.PI / 180.0);
                        Offset(p.Lat, p.Lon, east, north, out p.Lat, out p.Lon);
                        p.Track = (p.Track + 0.5) % 360.0;         // a slow turn, so none flies away for good
                        p.Feet = Math.Max(500, p.Feet + p.Climb / 60);
                        if (p.Feet > 40000 || p.Feet < 1000)
                        {
                            p.Climb = -p.Climb;
                        }
                    }
                    _messages += 400;
                }
            }
        }

        private static string Json()
        {
            CultureInfo ic = CultureInfo.InvariantCulture;
            double now = DateTimeOffset.UtcNow.ToUnixTimeMilliseconds() / 1000.0;
            StringBuilder b = new StringBuilder();
            lock (Gate)
            {
                // laid out as dump1090-fa writes it: "now" first, then "messages", then the list
                b.Append("{ \"now\" : ").Append(now.ToString("0.0", ic)).Append(",\n");
                b.Append("  \"messages\" : ").Append(_messages.ToString(ic)).Append(",\n");
                b.Append("  \"aircraft\" : [\n");
                for (int i = 0; i < Planes.Count; i++)
                {
                    Plane p = Planes[i];
                    b.Append("    {\"hex\":\"").Append(p.Hex).Append('"');
                    if (p.Hex.StartsWith("~", StringComparison.Ordinal))
                    {
                        b.Append(",\"type\":\"tisb_other\"");
                    }
                    else
                    {
                        b.Append(",\"type\":\"adsb_icao\"");
                    }
                    if (p.Flight.Length > 0)
                    {
                        b.Append(",\"flight\":\"").Append(p.Flight.PadRight(8)).Append('"');
                    }
                    if (p.Knots <= 0)
                    {
                        b.Append(",\"alt_baro\":\"ground\"");
                    }
                    else
                    {
                        b.Append(",\"alt_baro\":").Append(p.Feet.ToString(ic));
                        b.Append(",\"alt_geom\":").Append((p.Feet + 175).ToString(ic));
                        b.Append(",\"baro_rate\":").Append(p.Climb.ToString(ic));
                    }
                    b.Append(",\"gs\":").Append(p.Knots.ToString("0.0", ic));
                    b.Append(",\"track\":").Append(p.Track.ToString("0.0", ic));
                    b.Append(",\"squawk\":\"").Append(p.Squawk).Append('"');
                    b.Append(",\"category\":\"").Append(p.Category).Append('"');
                    b.Append(",\"lat\":").Append(p.Lat.ToString("0.000000", ic));
                    b.Append(",\"lon\":").Append(p.Lon.ToString("0.000000", ic));
                    b.Append(",\"nic\":8,\"rc\":186,\"seen_pos\":0.4,\"version\":2");
                    b.Append(",\"mlat\":[],\"tisb\":[],\"messages\":1234,\"seen\":0.1,\"rssi\":-18.2}");
                    b.Append(i + 1 < Planes.Count ? ",\n" : "\n");
                }
                b.Append("  ]\n}\n");
            }
            return b.ToString();
        }

        private static void Serve(TcpClient client)
        {
            try
            {
                using (client)
                {
                    client.ReceiveTimeout = 5000;
                    NetworkStream s = client.GetStream();
                    StreamReader r = new StreamReader(s, Encoding.ASCII);
                    string? first = r.ReadLine();
                    if (first == null)
                    {
                        return;
                    }
                    string? line = r.ReadLine();
                    while (!string.IsNullOrEmpty(line))
                    {
                        line = r.ReadLine();
                    }
                    string[] parts = first.Split(' ');
                    string path = parts.Length > 1 ? parts[1] : "";
                    string from = client.Client.RemoteEndPoint != null ? client.Client.RemoteEndPoint.ToString() ?? "" : "";
                    byte[] body;
                    string status;
                    if (path == "/data/aircraft.json")
                    {
                        body = Encoding.ASCII.GetBytes(Json());
                        status = "200 OK";
                    }
                    else
                    {
                        body = Encoding.ASCII.GetBytes("not here\n");
                        status = "404 Not Found";
                    }
                    string head = "HTTP/1.1 " + status + "\r\nContent-Type: application/json\r\nContent-Length: " + body.Length +
                                  "\r\nConnection: close\r\n\r\n";
                    byte[] h = Encoding.ASCII.GetBytes(head);
                    s.Write(h, 0, h.Length);
                    s.Write(body, 0, body.Length);
                    Console.WriteLine(DateTime.Now.ToString("HH:mm:ss", CultureInfo.InvariantCulture) + " " + from + " " +
                                      path + " " + status + ", " + body.Length + " bytes");
                }
            }
            catch (IOException)
            {
                // the board closed it early: it reads only the first bytes while it looks
            }
        }
    }
}
