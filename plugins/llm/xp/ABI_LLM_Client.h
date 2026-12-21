/* AbiWord
 *
 * Plugin d'outil : appelle un modèle de langage et renvoie le texte à insérer.
 * Ce n'est pas un filtre IE_Imp / IE_Exp.
 */

#ifndef ABI_LLM_CLIENT_H
#define ABI_LLM_CLIENT_H

#include <atomic>
#include <string>
#include <vector>

struct ABI_LLM_Settings
{
	std::string provider;
	std::string endpoint;
	std::string model;
	std::string apiKey;
	std::string prompt;
};

struct ABI_LLM_Turn
{
	std::string role;    // "user" ou "assistant"
	std::string content;
};

struct ABI_LLM_LocalModel
{
	std::string provider; // "ollama" ou "llama.cpp"
	std::string endpoint;
	std::string model;
};

struct ABI_LLM_Result
{
	bool ok;
	std::string text;
	std::string error;
};

/* Remplit les champs absents avec Ollama sur la machine locale. */
void abi_llm_apply_defaults(ABI_LLM_Settings & settings);

/* HTTPS partout ; HTTP seulement vers localhost / 127.0.0.1 / ::1. */
bool abi_llm_url_allowed(const std::string & url);

/* Adresse et corps JSON, après application des valeurs par défaut. */
std::string abi_llm_request_url(const ABI_LLM_Settings & settings);
std::string abi_llm_request_json(const ABI_LLM_Settings & settings,
				 const std::string & documentText);
std::string abi_llm_request_json_with_history(const ABI_LLM_Settings & settings,
					      const std::vector<ABI_LLM_Turn> & history,
					      const std::string & documentText);
std::string abi_llm_stream_request_url(const ABI_LLM_Settings & settings);
std::string abi_llm_stream_request_json(const ABI_LLM_Settings & settings,
					const std::string & documentText);
std::string abi_llm_stream_request_json_with_history(const ABI_LLM_Settings & settings,
						     const std::vector<ABI_LLM_Turn> & history,
						     const std::string & documentText);

/* Extrait le fragment de texte d'un événement JSON SSE (OpenAI/Ollama/Anthropic/Gemini). */
std::string abi_llm_extract_sse_delta(const std::string & jsonPayload);

/* Analyse les réponses JSON de découverte locale (Ollama /api/tags et llama.cpp /v1/models). */
std::vector<std::string> abi_llm_parse_ollama_tags(const std::string & json);
std::vector<std::string> abi_llm_parse_openai_models(const std::string & json);

/* Détecte les modèles locaux actifs sur Ollama (11434) et llama.cpp (8080). */
std::vector<ABI_LLM_LocalModel> abi_llm_detect_local_models(long timeoutMs = 600);

/* Lit une réponse déjà reçue. Aucun appel réseau. */
ABI_LLM_Result abi_llm_interpret(long httpStatus, const std::string & response);

using ABI_LLM_StreamCallback = void (*)(const std::string & delta, void * userdata);

/* Appel bloquant. À lancer hors du thread de l'interface. */
ABI_LLM_Result abi_llm_complete(const ABI_LLM_Settings & settings,
				const std::string & documentText);

/* Appel bloquant avec streaming SSE progressif. Repli automatique sur JSON complet. */
ABI_LLM_Result abi_llm_complete_stream(const ABI_LLM_Settings & settings,
				       const std::string & documentText,
				       ABI_LLM_StreamCallback onDelta,
				       void * userdata);

/* Appel bloquant avec historique multi-tours et streaming SSE progressif. */
ABI_LLM_Result abi_llm_complete_stream_with_history(const ABI_LLM_Settings & settings,
						    const std::vector<ABI_LLM_Turn> & history,
						    const std::string & documentText,
						    ABI_LLM_StreamCallback onDelta,
						    void * userdata);

/* Lu par libcurl pendant le transfert. Le déchargement du plugin le met à vrai. */
extern std::atomic<bool> abi_llm_stop_requested;

#endif
