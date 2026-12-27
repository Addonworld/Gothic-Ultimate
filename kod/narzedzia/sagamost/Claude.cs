// Rozmowa przez Claude API (oficjalne SDK). Klucz: ai\claude.klucz z launchera, a gdy go nie ma, zwykle miejsca SDK (zmienna srodowiska, logowanie ant).
using System.Runtime.CompilerServices; using System.Text.Json;
using Anthropic; using Anthropic.Exceptions; using Anthropic.Helpers; using Anthropic.Models.Beta.Messages;

class ClaudeChat(string model) {
    public const string Domyslny = "claude-opus-5-6";
    AnthropicClient client;
    static AnthropicClient Zrob() => Klucz.Wczytaj(Prog.Dir) is { Length: > 0 } k ? new AnthropicClient { ApiKey = k } : new AnthropicClient();

    // darmowe pytanie o model: sprawdza klucz i siec; zwraca "" albo powod po polsku
    public async Task<string> Sprawdz() {
        try { client = Zrob(); using var c = new CancellationTokenSource(10000); await client.Models.Retrieve(model, cancellationToken: c.Token); return ""; }
        catch (Exception e) { Prog.Log("claude: " + e.GetType().Name + ": " + e.Message.Split('\n')[0]); return Powod(e); }
    }
    public static string Powod(Exception e) => e switch {
        AnthropicUnauthorizedException => "brak klucza albo klucz jest nieprawidłowy",
        AnthropicForbiddenException => "ten klucz nie ma dostępu do modelu",
        AnthropicNotFoundException => "nie ma takiego modelu",
        AnthropicRateLimitException => "przekroczony limit zapytań, spróbuj za chwilę",
        AnthropicBadRequestException b when b.Message.Contains("credit balance") => "brak środków na koncie API",
        AnthropicBadRequestException => "Claude odrzucił zapytanie",
        Anthropic5xxException => "serwer Claude jest chwilowo niedostępny",
        AnthropicApiException => "błąd usługi Claude",
        HttpRequestException or AnthropicIOException or OperationCanceledException => "brak połączenia z internetem",
        _ => "brak klucza albo połączenia",
    };

    public async IAsyncEnumerable<string> Mow(string system, List<(bool ja, string tekst)> tury, Dictionary<string, JsonElement> schemat, [EnumeratorCancellation] CancellationToken ct) {
        var p = new MessageCreateParams {
            Model = model, MaxTokens = 4000,       // razem z mysleniem modelu; sama wypowiedz to ok. 200
            System = new List<BetaTextBlockParam> { new() { Text = system, CacheControl = new BetaCacheControlEphemeral() } },
            Messages = tury.Select(t => t.ja ? (BetaMessageParam)new BetaAssistantMessageParam { Content = t.tekst } : new BetaUserMessageParam { Content = t.tekst }).ToList(),
            OutputConfig = schemat == null ? new BetaOutputConfig { Effort = Effort.Low } : new BetaOutputConfig { Effort = Effort.Low, Format = new BetaJsonOutputFormat { Schema = schemat } },
        };
        // gdy zabezpieczenia modelu odrzuca zapytanie, odpowiada model zastepczy; Haiku tego nie obsluguje
        if (!model.Contains("haiku")) p = p with { Betas = ["server-side-fallback-2026-07-01"], Fallbacks = new Default() };
        var agg = new BetaMessageContentAggregator();
        await foreach (var e in client.Beta.Messages.CreateStreaming(p, ct).CollectAsync(agg).WithCancellation(ct))
            if (e.TryPickContentBlockDelta(out var d) && d.Delta.TryPickText(out var t)) yield return t.Text;
        var m = agg.Message(); string stop = m.StopReason?.Raw(); Prog.Log($"claude: {stop}, wejscie {m.Usage.InputTokens}, z pamieci podrecznej {m.Usage.CacheReadInputTokens ?? 0}, wyjscie {m.Usage.OutputTokens}");
        if (stop != "end_turn") throw new InvalidOperationException("Claude przerwał odpowiedź: " + stop);
    }
}
