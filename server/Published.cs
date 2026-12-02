using System;
using System.Collections.Generic;
using System.Globalization;
using System.Net.Http;
using System.Text.RegularExpressions;
using System.Threading;
using System.Threading.Tasks;
using Microsoft.Extensions.Hosting;
using Microsoft.Extensions.Logging;
using Microsoft.Extensions.Options;

namespace RadarStats;

/// <summary>
/// The versions the site has published, read from its fw/versions.json every half hour. A flash is counted only for
/// one of them: a stranger posting made-up versions ("999.1", "12.34.56") filled a build's MaxVersions, and from then
/// on every real new version was refused, for good (the 2026-11-27 review). No list read yet, or no VersionsUrl: the
/// version's form alone, as before.
/// A version not on the list read is looked for again at once, at most once a minute: the site publishes a version
/// and its list together, and with only the half-hourly read every flash of a new version in its first minutes,
/// the busiest ones, was refused and never counted (the review of 2026-12-02). A read that failed is tried again in
/// two minutes, not thirty.
/// </summary>
public sealed class Published : BackgroundService
{
    private static readonly Regex VersionField =
        new Regex("\"version\":\\s*\"([0-9]{1,3}(?:\\.[0-9]{1,3}){1,3})\"", RegexOptions.CultureInvariant);
    private static readonly TimeSpan Every = TimeSpan.FromMinutes(30);
    private static readonly TimeSpan AfterFailing = TimeSpan.FromMinutes(2);
    private static readonly TimeSpan MissAgain = TimeSpan.FromMinutes(1);

    private readonly HttpClient _http = new HttpClient { Timeout = TimeSpan.FromSeconds(20) };
    private readonly SemaphoreSlim _reading = new SemaphoreSlim(1, 1);
    private readonly string _url;
    private readonly ILogger<Published> _log;
    private volatile HashSet<string>? _versions;
    private DateTime _lastMissRead = DateTime.MinValue;   // UTC, under _reading

    public Published(IOptions<StatsOptions> options, ILogger<Published> log)
    {
        _url = options.Value.VersionsUrl;
        _log = log;
    }

    /// <summary>True for a version the site has published, or for any while no list has been read.</summary>
    public bool Has(string version)
    {
        HashSet<string>? now = _versions;
        return now == null || now.Contains(version);
    }

    /// <summary>
    /// As Has, but a version missing from the list read makes it read the list again first, at most once a minute
    /// whatever is asked: a stranger's made-up versions cost one read a minute, no more.
    /// </summary>
    public async Task<bool> HasAsync(string version, CancellationToken ct)
    {
        if (Has(version) || string.IsNullOrEmpty(_url))
        {
            return Has(version);
        }
        try
        {
            await _reading.WaitAsync(ct);
        }
        catch (OperationCanceledException)
        {
            return Has(version);                       // the page went away meanwhile: the list as it is
        }
        try
        {
            if (!Has(version) && DateTime.UtcNow - _lastMissRead >= MissAgain)
            {
                _lastMissRead = DateTime.UtcNow;
                await ReadAsync(CancellationToken.None);   // 20 s at most; a page leaving does not cut it half way
            }
        }
        finally
        {
            _reading.Release();
        }
        return Has(version);
    }

    protected override async Task ExecuteAsync(CancellationToken stoppingToken)
    {
        if (string.IsNullOrEmpty(_url))
        {
            return;
        }
        while (!stoppingToken.IsCancellationRequested)
        {
            bool read;
            try
            {
                await _reading.WaitAsync(stoppingToken);
            }
            catch (OperationCanceledException)
            {
                return;
            }
            try
            {
                read = await ReadAsync(stoppingToken);
            }
            finally
            {
                _reading.Release();
            }
            try
            {
                await Task.Delay(read ? Every : AfterFailing, stoppingToken);
            }
            catch (TaskCanceledException)
            {
                return;
            }
        }
    }

    // one read of the list, under _reading. the time on the address so no cache on the way answers with the old one.
    // false: not read (the last list stays)
    private async Task<bool> ReadAsync(CancellationToken ct)
    {
        string fresh = _url + (_url.Contains('?') ? "&" : "?") + "at=" +
                       DateTimeOffset.UtcNow.ToUnixTimeSeconds().ToString(CultureInfo.InvariantCulture);
        try
        {
            string json = await _http.GetStringAsync(fresh, ct);
            HashSet<string> found = new HashSet<string>(StringComparer.Ordinal);
            foreach (Match m in VersionField.Matches(json))
            {
                found.Add(m.Groups[1].Value);
            }
            if (found.Count == 0)
            {
                return false;                          // one that came empty or broken: the last list stays
            }
            _versions = found;
            return true;
        }
        catch (HttpRequestException e)
        {
            _log.LogWarning("the site's versions not read: {Message}", e.Message);
        }
        catch (TaskCanceledException) when (!ct.IsCancellationRequested)
        {
            _log.LogWarning("the site's versions not read: no answer in 20 s");
        }
        return false;
    }

    public override void Dispose()
    {
        _http.Dispose();
        _reading.Dispose();
        base.Dispose();
    }
}
