#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include <cstdio>
#include <string>

#include "ABI_LLM_Client.h"

namespace {

int g_failures = 0;

void expect(bool condition, const char * message)
{
	if (condition)
		return;
	std::fprintf(stderr, "echec: %s\n", message);
	++g_failures;
}

void expect_has(const std::string & text, const char * fragment, const char * message)
{
	if (text.find(fragment) != std::string::npos)
		return;
	std::fprintf(stderr, "echec: %s\n  texte: %s\n  absent: %s\n", message, text.c_str(), fragment);
	++g_failures;
}

void expect_eq(const std::string & text, const char * wanted, const char * message)
{
	if (text == wanted)
		return;
	std::fprintf(stderr, "echec: %s\n  obtenu: %s\n  voulu:  %s\n", message, text.c_str(), wanted);
	++g_failures;
}

} // namespace

int main()
{
	ABI_LLM_Settings empty;
	abi_llm_apply_defaults(empty);
	expect_eq(empty.provider, "ollama", "le fournisseur vide devient Ollama");
	expect_eq(empty.model, "llama3.2", "le modele local par defaut");
	expect_eq(empty.endpoint, "http://127.0.0.1:11434/v1/chat/completions", "l'adresse locale par defaut");
	expect_eq(empty.prompt, "Reponds a la demande en tenant compte du document.", "la consigne par defaut");

	ABI_LLM_Settings openai;
	openai.provider = "OpenAI";
	openai.apiKey = "secret";
	abi_llm_apply_defaults(openai);
	expect_eq(openai.model, "gpt-4o-mini", "OpenAI recoit son modele");
	expect_eq(abi_llm_request_url(openai), "https://api.openai.com/v1/chat/completions", "l'adresse OpenAI");
	const std::string openaiBody = abi_llm_request_json(openai, "Il dit \"bonjour\"\npuis part.");
	expect_has(openaiBody, "\"model\":\"gpt-4o-mini\"", "le corps OpenAI nomme le modele");
	expect_has(openaiBody, "\"stream\":false", "le corps OpenAI/Ollama desactive le streaming");
	expect_has(openaiBody, "Il dit \\\"bonjour\\\"\\npuis part.", "les guillemets et le retour sont echappes");
	expect(openaiBody.find("secret") == std::string::npos, "la cle n'est pas dans le corps OpenAI");

	ABI_LLM_Settings kept = openai;
	kept.endpoint = "http://127.0.0.1:8080/v1/chat/completions";
	kept.model = "local-model";
	abi_llm_apply_defaults(kept);
	expect_eq(abi_llm_request_url(kept), "http://127.0.0.1:8080/v1/chat/completions", "une adresse libre est conservee");
	expect_has(abi_llm_request_json(kept, ""), "\"model\":\"local-model\"", "un modele libre est conserve");
	expect(abi_llm_url_allowed("http://127.0.0.1:11434/v1/chat/completions"), "HTTP local 127.0.0.1 est autorise");
	expect(abi_llm_url_allowed("http://localhost:8080/v1/chat/completions"), "HTTP localhost est autorise");
	expect(abi_llm_url_allowed("http://[::1]:8080/v1/chat/completions"), "HTTP IPv6 loopback est autorise");
	expect(!abi_llm_url_allowed("http://example.com/v1/chat/completions"), "HTTP distant est refuse");
	expect(abi_llm_url_allowed("https://api.openai.com/v1/chat/completions"), "HTTPS distant est autorise");
	ABI_LLM_Settings remoteHttp;
	remoteHttp.endpoint = "http://example.com/v1/chat/completions";
	const ABI_LLM_Result refused = abi_llm_complete(remoteHttp, "texte");
	expect(!refused.ok, "un appel HTTP distant est refuse avant le reseau");

	ABI_LLM_Settings anthropic;
	anthropic.provider = "anthropic";
	const std::string anthropicBody = abi_llm_request_json(anthropic, "Texte");
	expect_has(anthropicBody, "\"model\":\"claude-3-5-haiku-latest\"", "le modele Anthropic");
	expect_has(anthropicBody, "\"max_tokens\":4096", "Anthropic limite la reponse a 4096 jetons");
	expect_has(anthropicBody, "\"system\":", "Anthropic recoit la consigne systeme");
	expect(anthropicBody.find("\"role\":\"system\"") == std::string::npos, "Anthropic n'utilise pas le role systeme d'OpenAI");

	ABI_LLM_Settings gemini;
	gemini.provider = "gemini";
	gemini.apiKey = "clef";
	expect_eq(abi_llm_request_url(gemini),
		  "https://generativelanguage.googleapis.com/v1beta/models/gemini-2.0-flash:generateContent",
		  "Gemini place le modele dans l'adresse sans exposer la cle");
	const std::string geminiBody = abi_llm_request_json(gemini, "Suite");
	expect_has(geminiBody, "\"system_instruction\":{\"parts\":[{\"text\":", "Gemini utilise system_instruction");
	expect_has(geminiBody, "\"contents\":[{\"parts\":[{\"text\":", "le corps Gemini");
	expect(geminiBody.find("clef") == std::string::npos, "la cle Gemini reste hors du corps");

	ABI_LLM_Settings geminiModel;
	geminiModel.provider = "gemini";
	geminiModel.model = "gemini-2.5-pro";
	geminiModel.endpoint = "https://generativelanguage.googleapis.com/v1beta/models/gemini-2.0-flash:generateContent";
	expect_has(abi_llm_request_url(geminiModel), "models/gemini-2.5-pro:generateContent", "un modele Gemini remplace l'adresse officielle");

	ABI_LLM_Settings geminiPrefix;
	geminiPrefix.provider = "gemini";
	geminiPrefix.model = "gemini-2.0-flash";
	geminiPrefix.endpoint = "https://generativelanguage.googleapis.com/v1beta/models/gemini-2.0-flash-lite:generateContent";
	expect_eq(abi_llm_request_url(geminiPrefix),
		  "https://generativelanguage.googleapis.com/v1beta/models/gemini-2.0-flash:generateContent",
		  "un prefixe de modele Gemini ne trompe plus la detection d'URL");

	ABI_LLM_Result openaiAnswer = abi_llm_interpret(200,
		"{\"choices\":[{\"message\":{\"role\":\"assistant\",\"content\":\"Bonjour\"}}]}");
	expect(openaiAnswer.ok, "une reponse OpenAI est acceptee");
	expect_eq(openaiAnswer.text, "Bonjour", "le texte OpenAI");

	ABI_LLM_Result anthropicAnswer = abi_llm_interpret(200,
		"{\"content\":[{\"type\":\"text\",\"text\":\"Salut\"}]}");
	expect(anthropicAnswer.ok, "une reponse Anthropic est acceptee");
	expect_eq(anthropicAnswer.text, "Salut", "le texte Anthropic");

	ABI_LLM_Result anthropicMulti = abi_llm_interpret(200,
		"{\"content\":[{\"type\":\"text\",\"text\":\"Premiere\"},{\"type\":\"text\",\"text\":\"Seconde\"}]}");
	expect(anthropicMulti.ok, "une reponse Anthropic multi-blocs est acceptee");
	expect_eq(anthropicMulti.text, "Premiere\nSeconde", "les blocs Anthropic sont separes par un saut de ligne");

	ABI_LLM_Result geminiAnswer = abi_llm_interpret(200,
		"{\"candidates\":[{\"content\":{\"parts\":[{\"text\":\"Voici\"}]}}]}");
	expect(geminiAnswer.ok, "une reponse Gemini est acceptee");
	expect_eq(geminiAnswer.text, "Voici", "le texte Gemini");

	// Profil Mistral + requetes streaming SSE
	ABI_LLM_Settings mistral;
	mistral.provider = "Mistral";
	abi_llm_apply_defaults(mistral);
	expect_eq(mistral.model, "mistral-small-latest", "Mistral recoit son modele par defaut");
	expect_eq(abi_llm_request_url(mistral), "https://api.mistral.ai/v1/chat/completions", "l'adresse Mistral");
	expect_has(abi_llm_stream_request_json(mistral, "Test"), "\"stream\":true", "le corps streaming active stream:true");
	expect_has(abi_llm_stream_request_json(anthropic, "Test"), "\"stream\":true", "Anthropic streaming active stream:true");
	expect_has(abi_llm_stream_request_url(gemini), ":streamGenerateContent?alt=sse", "Gemini streaming utilise streamGenerateContent?alt=sse");

	expect_eq(abi_llm_extract_sse_delta("{\"choices\":[{\"delta\":{\"content\":\"Bon\"}}]}"),
		  "Bon", "delta SSE OpenAI/Ollama/Mistral");
	expect_eq(abi_llm_extract_sse_delta("{\"type\":\"content_block_delta\",\"delta\":{\"type\":\"text_delta\",\"text\":\"jour\"}}"),
		  "jour", "delta SSE Anthropic");
	expect_eq(abi_llm_extract_sse_delta("{\"candidates\":[{\"content\":{\"parts\":[{\"text\":\" !\"}]}}]}"),
		  " !", "delta SSE Gemini");
	expect_eq(abi_llm_extract_sse_delta("not json"), "", "delta SSE invalide ignore");

	ABI_LLM_Result geminiMulti = abi_llm_interpret(200,
		"{\"candidates\":[{\"content\":{\"parts\":[{\"text\":\"Ligne 1\"},{\"text\":\"Ligne 2\"}]}}]}");
	expect(geminiMulti.ok, "une reponse Gemini multi-blocs est acceptee");
	expect_eq(geminiMulti.text, "Ligne 1\nLigne 2", "les blocs Gemini sont separes par un saut de ligne");

	ABI_LLM_Result embeddedKey = abi_llm_interpret(200,
		"{\"choices\":[{\"message\":{\"role\":\"assistant\",\"content\":\"Exemple {\\\"content\\\":\\\"faux\\\"} ok\"}}]}");
	expect(embeddedKey.ok, "une cle imbriquee dans le texte ne perturbe pas le parseur");
	expect_eq(embeddedKey.text, "Exemple {\"content\":\"faux\"} ok", "le texte contenant une cle JSON est preserve");

	ABI_LLM_Result last = abi_llm_interpret(200,
		"{\"content\":\"premier\",\"content\":\"second\"}");
	expect_eq(last.text, "second", "la derniere valeur content gagne");

	ABI_LLM_Result accent = abi_llm_interpret(200, "{\"content\":\"caf\\u00e9\"}");
	expect_eq(accent.text, "caf\xc3\xa9", "un echappement unicode devient de l'UTF-8");

	ABI_LLM_Result emoji = abi_llm_interpret(200, "{\"content\":\"\\uD83D\\uDE00\"}");
	expect_eq(emoji.text, "\xf0\x9f\x98\x80", "une paire de substituts devient un caractere UTF-8");

	ABI_LLM_Result rawUtf8 = abi_llm_interpret(200,
		"{\"content\":\"\xc3\xa9\xc3\xa0\xc3\xa8\xc3\xb9\xc3\xa7 \xe2\x80\x94 \xe2\x82\xac\"}");
	expect(rawUtf8.ok, "une reponse contenant de l'UTF-8 brut est acceptee");
	expect_eq(rawUtf8.text, "\xc3\xa9\xc3\xa0\xc3\xa8\xc3\xb9\xc3\xa7 \xe2\x80\x94 \xe2\x82\xac",
		  "l'UTF-8 brut n'est pas double-encode");

	ABI_LLM_Result mixedUtf8 = abi_llm_interpret(200,
		"{\"content\":\"Caf\xc3\xa9 \\u00e9l\xc3\xa8ve\"}");
	expect_eq(mixedUtf8.text, "Caf\xc3\xa9 \xc3\xa9l\xc3\xa8ve",
		  "l'UTF-8 brut et les echappements unicode cohabitent");

	ABI_LLM_Result denied = abi_llm_interpret(401, "{\"error\":{\"message\":\"cle refusee\"}}");
	expect(!denied.ok, "une erreur HTTP n'est pas un texte a inserer");
	expect_eq(denied.error, "HTTP 401 : cle refusee", "le message d'erreur est conserve");

	ABI_LLM_Result emptyAnswer = abi_llm_interpret(200, "{}");
	expect(!emptyAnswer.ok, "une reponse sans texte est refusee");
	expect_eq(emptyAnswer.error, "Le modele n'a pas renvoye de texte.", "l'absence de texte est expliquee");

	ABI_LLM_Result geminiGrounding = abi_llm_interpret(200,
		"{\"candidates\":[{\"content\":{\"parts\":[{\"text\":\"Reponse utile\"}]},\"groundingMetadata\":{\"searchEntryPoint\":{\"text\":\"Bruit\"}}}]}");
	expect(geminiGrounding.ok, "Gemini avec groundingMetadata est accepte");
	expect_eq(geminiGrounding.text, "Reponse utile", "groundingMetadata n'est pas concatene au texte");

	ABI_LLM_Result anthropicThinking = abi_llm_interpret(200,
		"{\"content\":[{\"type\":\"thinking\",\"text\":\"Interne\"},{\"type\":\"text\",\"text\":\"Final\"}]}");
	expect(anthropicThinking.ok, "Anthropic avec bloc thinking est accepte");
	expect_eq(anthropicThinking.text, "Final", "le bloc thinking Anthropic est ignore");

	ABI_LLM_Result ollamaNative = abi_llm_interpret(200,
		"{\"message\":{\"role\":\"assistant\",\"content\":\"Bonjour Ollama\"}}");
	expect(ollamaNative.ok, "Ollama /api/chat natif est accepte");
	expect_eq(ollamaNative.text, "Bonjour Ollama", "le texte Ollama /api/chat est extrait");

	ABI_LLM_Result nulStripped = abi_llm_interpret(200,
		"{\"content\":\"ab\\u0000cd\"}");
	expect(nulStripped.ok, "un caractere NUL echappe est filtre");
	expect_eq(nulStripped.text, "abcd", "NUL ne tronque plus la reponse");

	ABI_LLM_Result truncatedJson = abi_llm_interpret(200,
		"{\"choices\":[{\"message\":{\"content\":\"tronque");
	expect(!truncatedJson.ok, "un JSON tronque est rejete");

	ABI_LLM_Result redirect302 = abi_llm_interpret(302, "Moved Temporarily");
	expect(!redirect302.ok, "une redirection HTTP 3xx est traitee comme erreur");
	expect_has(redirect302.error, "HTTP 302 : Moved Temporarily", "l'extrait HTTP non-JSON est conserve");

	ABI_LLM_Result refusal = abi_llm_interpret(200,
		"{\"choices\":[{\"message\":{\"role\":\"assistant\",\"content\":null,\"refusal\":\"Demande refusee\"}}]}");
	expect(!refusal.ok, "un refus OpenAI n'est pas insere comme texte");
	expect_eq(refusal.error, "Demande refusee", "le motif de refus OpenAI est remonte");

	// Fournisseur local llama.cpp
	ABI_LLM_Settings llamacpp;
	llamacpp.provider = "llama.cpp";
	abi_llm_apply_defaults(llamacpp);
	expect_eq(llamacpp.model, "local-model", "llama.cpp recoit son modele par defaut");
	expect_eq(abi_llm_request_url(llamacpp), "http://127.0.0.1:8080/v1/chat/completions", "l'adresse locale llama.cpp");

	// Decouverte des modeles locaux (Ollama /api/tags et llama.cpp /v1/models)
	const std::vector<std::string> ollamaTags = abi_llm_parse_ollama_tags(
		"{\"models\":[{\"name\":\"llama3.2:latest\"},{\"model\":\"mistral:7b\"}]}");
	expect(ollamaTags.size() == 2, "deux modeles Ollama sont extraits");
	if (ollamaTags.size() == 2)
	{
		expect_eq(ollamaTags[0], "llama3.2:latest", "premier modele Ollama");
		expect_eq(ollamaTags[1], "mistral:7b", "second modele Ollama (champ model)");
	}
	expect(abi_llm_parse_ollama_tags("{invalid").empty(), "un JSON /api/tags invalide renvoie une liste vide");

	const std::vector<std::string> llamaModels = abi_llm_parse_openai_models(
		"{\"object\":\"list\",\"data\":[{\"id\":\"qwen2.5-7b.gguf\"},{\"id\":\"phi-3.gguf\"}]}");
	expect(llamaModels.size() == 2, "deux modeles llama.cpp /v1/models sont extraits");
	if (llamaModels.size() == 2)
	{
		expect_eq(llamaModels[0], "qwen2.5-7b.gguf", "premier modele llama.cpp");
		expect_eq(llamaModels[1], "phi-3.gguf", "second modele llama.cpp");
	}
	expect(abi_llm_parse_openai_models("{}").empty(), "un JSON /v1/models sans data renvoie une liste vide");

	// Historique conversationnel multi-tours (OpenAI/Ollama, Anthropic, Gemini)
	const std::vector<ABI_LLM_Turn> history = {
		{"user", "Premier tour"},
		{"assistant", "Premiere reponse"}
	};
	const std::string openaiHist = abi_llm_stream_request_json_with_history(openai, history, "Deuxieme tour");
	expect_has(openaiHist, "\"stream\":true", "le corps OpenAI multi-tours active le streaming");
	expect_has(openaiHist, "{\"role\":\"user\",\"content\":\"Premier tour\"}", "OpenAI inclut le tour utilisateur precedent");
	expect_has(openaiHist, "{\"role\":\"assistant\",\"content\":\"Premiere reponse\"}", "OpenAI inclut la reponse precedente");
	expect_has(openaiHist, "Deuxieme tour", "OpenAI inclut le nouveau tour");

	const std::string anthropicHist = abi_llm_request_json_with_history(anthropic, history, "Suite");
	expect_has(anthropicHist, "{\"role\":\"user\",\"content\":\"Premier tour\"},{\"role\":\"assistant\",\"content\":\"Premiere reponse\"}",
		   "Anthropic conserve l'historique multi-tours");

	const std::string geminiHist = abi_llm_request_json_with_history(gemini, history, "Suite");
	expect_has(geminiHist, "{\"role\":\"user\",\"parts\":[{\"text\":\"Premier tour\"}]}", "Gemini inclut le tour utilisateur");
	expect_has(geminiHist, "{\"role\":\"model\",\"parts\":[{\"text\":\"Premiere reponse\"}]}", "Gemini convertit assistant en role model");

	// Politique URL : HTTPS ou HTTP strictement local (rejet userinfo '@', '?', '#', '\')
	expect(abi_llm_url_allowed("https://api.openai.com/v1/chat/completions"), "HTTPS distant autorise");
	expect(abi_llm_url_allowed("http://127.0.0.1:11434/api/chat"), "HTTP loopback IPv4 autorise");
	expect(abi_llm_url_allowed("http://localhost:8080/v1/chat/completions"), "HTTP localhost autorise");
	expect(abi_llm_url_allowed("http://[::1]:11434/api/chat"), "HTTP loopback IPv6 autorise");
	expect(!abi_llm_url_allowed("http://evil.example/v1/chat/completions"), "HTTP distant refuse");
	expect(!abi_llm_url_allowed("http://127.0.0.1:80@evil.example/v1"), "userinfo @ vers hote distant refuse");
	expect(!abi_llm_url_allowed("http://localhost@evil.example/v1"), "userinfo localhost@ refuse");
	expect(!abi_llm_url_allowed("http://[::1]@evil.example/v1"), "userinfo [::1]@ refuse");
	expect(!abi_llm_url_allowed("http://localhost\\@evil.example/v1"), "antislash dans autorite refuse");

	if (g_failures != 0)
	{
		std::fprintf(stderr, "%d echec(s)\n", g_failures);
		return 1;
	}
	return 0;
}
