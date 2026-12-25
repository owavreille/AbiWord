#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#include <atomic>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include <curl/curl.h>

#include "ABI_LLM_Client.h"

namespace {

bool ensure_curl_global_init()
{
	static std::once_flag s_curlInitOnce;
	static bool s_curlInitOk = false;
	std::call_once(s_curlInitOnce, []() {
		s_curlInitOk = (curl_global_init(CURL_GLOBAL_DEFAULT) == CURLE_OK);
	});
	return s_curlInitOk;
}

void secure_wipe(std::string & s)
{
	if (s.empty())
		return;
	volatile unsigned char * p = reinterpret_cast<volatile unsigned char *>(&s[0]);
	for (std::size_t i = 0; i < s.size(); ++i)
		p[i] = 0;
	s.clear();
}

void append_utf8(std::string & out, unsigned long code)
{
	// Drop embedded NUL bytes so C/GTK/Win32 APIs never truncate text.
	if (code == 0)
		return;
	if (code < 0x80)
	{
		out.push_back(static_cast<char>(code));
	}
	else if (code < 0x800)
	{
		out.push_back(static_cast<char>(0xC0 | (code >> 6)));
		out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
	}
	else if (code < 0x10000)
	{
		out.push_back(static_cast<char>(0xE0 | (code >> 12)));
		out.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3F)));
		out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
	}
	else
	{
		out.push_back(static_cast<char>(0xF0 | (code >> 18)));
		out.push_back(static_cast<char>(0x80 | ((code >> 12) & 0x3F)));
		out.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3F)));
		out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
	}
}

std::string json_escape(const std::string & text)
{
	std::string out;
	out.reserve(text.size() + 8);
	for (unsigned char c : text)
	{
		switch (c)
		{
		case '"': out += "\\\""; break;
		case '\\': out += "\\\\"; break;
		case '\n': out += "\\n"; break;
		case '\r': out += "\\r"; break;
		case '\t': out += "\\t"; break;
		default:
			if (c < 0x20)
			{
				char buf[8];
				std::snprintf(buf, sizeof(buf), "\\u%04x", c);
				out += buf;
			}
			else
			{
				out.push_back(static_cast<char>(c));
			}
			break;
		}
	}
	return out;
}

std::string url_encode_segment(const std::string & text)
{
	static const char kHex[] = "0123456789ABCDEF";
	std::string out;
	out.reserve(text.size());
	for (unsigned char c : text)
	{
		const bool safe = (c >= 'A' && c <= 'Z')
			|| (c >= 'a' && c <= 'z')
			|| (c >= '0' && c <= '9')
			|| c == '-' || c == '_' || c == '.';
		if (safe)
		{
			out.push_back(static_cast<char>(c));
		}
		else
		{
			out.push_back('%');
			out.push_back(kHex[(c >> 4) & 0x0F]);
			out.push_back(kHex[c & 0x0F]);
		}
	}
	return out;
}

int hex_value(char c)
{
	if (c >= '0' && c <= '9')
		return c - '0';
	if (c >= 'a' && c <= 'f')
		return c - 'a' + 10;
	if (c >= 'A' && c <= 'F')
		return c - 'A' + 10;
	return -1;
}

std::string json_unescape(const std::string & raw)
{
	std::string out;
	out.reserve(raw.size());
	unsigned long pending = 0;
	for (std::size_t i = 0; i < raw.size(); ++i)
	{
		char c = raw[i];
		if (c == '\0')
			continue;
		if (c != '\\' || i + 1 >= raw.size())
		{
			if (pending)
			{
				append_utf8(out, 0xFFFD);
				pending = 0;
			}
			out.push_back(c);
			continue;
		}
		unsigned long code = 0;
		char e = raw[++i];
		switch (e)
		{
		case '"':
		case '\\':
		case '/': code = static_cast<unsigned char>(e); break;
		case 'b': code = '\b'; break;
		case 'f': code = '\f'; break;
		case 'n': code = '\n'; break;
		case 'r': code = '\r'; break;
		case 't': code = '\t'; break;
		case 'u':
			if (i + 4 < raw.size())
			{
				int h0 = hex_value(raw[i + 1]);
				int h1 = hex_value(raw[i + 2]);
				int h2 = hex_value(raw[i + 3]);
				int h3 = hex_value(raw[i + 4]);
				if (h0 >= 0 && h1 >= 0 && h2 >= 0 && h3 >= 0)
				{
					code = static_cast<unsigned long>((h0 << 12) | (h1 << 8) | (h2 << 4) | h3);
					i += 4;
					break;
				}
			}
			code = 'u';
			break;
		default:
			if (pending)
			{
				append_utf8(out, 0xFFFD);
				pending = 0;
			}
			if (e != '\0')
				out.push_back(e);
			continue;
		}
		if (pending)
		{
			if (code >= 0xDC00 && code <= 0xDFFF)
			{
				unsigned long full = 0x10000 + (((pending - 0xD800) << 10) | (code - 0xDC00));
				append_utf8(out, full);
				pending = 0;
				continue;
			}
			append_utf8(out, 0xFFFD);
			pending = 0;
		}
		if (code >= 0xD800 && code <= 0xDBFF)
		{
			pending = code;
			continue;
		}
		if (code >= 0xDC00 && code <= 0xDFFF)
			code = 0xFFFD;
		append_utf8(out, code);
	}
	if (pending)
		append_utf8(out, 0xFFFD);
	return out;
}

// Strict recursive-descent JSON parser (bounded depth, rejects truncated input).
struct JsonValue
{
	enum Type { Null, Bool, Number, String, Array, Object };
	Type type = Null;
	std::string str;
	std::vector<JsonValue> arr;
	std::vector<std::pair<std::string, JsonValue>> obj;

	const JsonValue * get(const char * key) const
	{
		if (type != Object)
			return nullptr;
		// Last occurrence wins for duplicate keys.
		for (std::size_t idx = obj.size(); idx > 0; --idx)
		{
			if (obj[idx - 1].first == key)
				return &obj[idx - 1].second;
		}
		return nullptr;
	}

	const JsonValue * at(std::size_t index) const
	{
		if (type != Array || index >= arr.size())
			return nullptr;
		return &arr[index];
	}
};

void skip_ws(const std::string & json, std::size_t & i)
{
	while (i < json.size() && (json[i] == ' ' || json[i] == '\t' || json[i] == '\r' || json[i] == '\n'))
		++i;
}

bool read_json_string(const std::string & json, std::size_t & i, std::string & decoded)
{
	if (i >= json.size() || json[i] != '"')
		return false;
	++i;
	std::string raw;
	while (i < json.size())
	{
		const char c = json[i];
		if (c == '\\')
		{
			if (i + 1 >= json.size())
				return false;
			raw.push_back('\\');
			raw.push_back(json[i + 1]);
			i += 2;
			continue;
		}
		if (c == '"')
		{
			++i;
			decoded = json_unescape(raw);
			return true;
		}
		if (static_cast<unsigned char>(c) < 0x20)
			return false;
		raw.push_back(c);
		++i;
	}
	// EOF without closing quote: truncated JSON.
	return false;
}

bool parse_json_value(const std::string & json, std::size_t & i, JsonValue & out, int depth)
{
	if (depth > 64)
		return false;
	skip_ws(json, i);
	if (i >= json.size())
		return false;

	const char c = json[i];
	if (c == '"')
	{
		out.type = JsonValue::String;
		return read_json_string(json, i, out.str);
	}
	if (c == '{')
	{
		out.type = JsonValue::Object;
		++i;
		skip_ws(json, i);
		if (i < json.size() && json[i] == '}')
		{
			++i;
			return true;
		}
		while (i < json.size())
		{
			skip_ws(json, i);
			std::string key;
			if (!read_json_string(json, i, key))
				return false;
			skip_ws(json, i);
			if (i >= json.size() || json[i] != ':')
				return false;
			++i;
			JsonValue val;
			if (!parse_json_value(json, i, val, depth + 1))
				return false;
			out.obj.emplace_back(std::move(key), std::move(val));
			skip_ws(json, i);
			if (i >= json.size())
				return false;
			if (json[i] == ',')
			{
				++i;
				continue;
			}
			if (json[i] == '}')
			{
				++i;
				return true;
			}
			return false;
		}
		return false;
	}
	if (c == '[')
	{
		out.type = JsonValue::Array;
		++i;
		skip_ws(json, i);
		if (i < json.size() && json[i] == ']')
		{
			++i;
			return true;
		}
		while (i < json.size())
		{
			JsonValue elem;
			if (!parse_json_value(json, i, elem, depth + 1))
				return false;
			out.arr.push_back(std::move(elem));
			skip_ws(json, i);
			if (i >= json.size())
				return false;
			if (json[i] == ',')
			{
				++i;
				continue;
			}
			if (json[i] == ']')
			{
				++i;
				return true;
			}
			return false;
		}
		return false;
	}
	if (json.compare(i, 4, "true") == 0)
	{
		out.type = JsonValue::Bool;
		i += 4;
		return true;
	}
	if (json.compare(i, 5, "false") == 0)
	{
		out.type = JsonValue::Bool;
		i += 5;
		return true;
	}
	if (json.compare(i, 4, "null") == 0)
	{
		out.type = JsonValue::Null;
		i += 4;
		return true;
	}
	if (c == '-' || (c >= '0' && c <= '9'))
	{
		out.type = JsonValue::Number;
		if (json[i] == '-')
			++i;
		if (i >= json.size() || json[i] < '0' || json[i] > '9')
			return false;
		while (i < json.size() && json[i] >= '0' && json[i] <= '9')
			++i;
		if (i < json.size() && json[i] == '.')
		{
			++i;
			if (i >= json.size() || json[i] < '0' || json[i] > '9')
				return false;
			while (i < json.size() && json[i] >= '0' && json[i] <= '9')
				++i;
		}
		if (i < json.size() && (json[i] == 'e' || json[i] == 'E'))
		{
			++i;
			if (i < json.size() && (json[i] == '+' || json[i] == '-'))
				++i;
			if (i >= json.size() || json[i] < '0' || json[i] > '9')
				return false;
			while (i < json.size() && json[i] >= '0' && json[i] <= '9')
				++i;
		}
		return true;
	}
	return false;
}

bool parse_json(const std::string & json, JsonValue & root)
{
	std::size_t i = 0;
	if (!parse_json_value(json, i, root, 0))
		return false;
	skip_ws(json, i);
	return i == json.size();
}

void append_block(std::string & out, const std::string & block)
{
	if (block.empty())
		return;
	if (!out.empty())
		out.push_back('\n');
	out += block;
}

std::string extract_error_message(const JsonValue & root)
{
	if (const JsonValue * err = root.get("error"))
	{
		if (err->type == JsonValue::String && !err->str.empty())
			return err->str;
		if (const JsonValue * msg = err->get("message"))
		{
			if (msg->type == JsonValue::String && !msg->str.empty())
				return msg->str;
		}
	}
	if (const JsonValue * msg = root.get("message"))
	{
		if (msg->type == JsonValue::String && !msg->str.empty())
			return msg->str;
	}
	return std::string();
}

std::string extract_answer_text(const JsonValue & root, std::string & refusalOut)
{
	// 1. OpenAI / Ollama /v1/chat/completions: choices[0].message.content
	if (const JsonValue * choices = root.get("choices"))
	{
		if (const JsonValue * first = choices->at(0))
		{
			if (const JsonValue * msg = first->get("message"))
			{
				if (const JsonValue * content = msg->get("content"))
				{
					if (content->type == JsonValue::String && !content->str.empty())
						return content->str;
				}
				if (const JsonValue * refusal = msg->get("refusal"))
				{
					if (refusal->type == JsonValue::String && !refusal->str.empty())
						refusalOut = refusal->str;
				}
			}
			if (const JsonValue * txt = first->get("text"))
			{
				if (txt->type == JsonValue::String && !txt->str.empty())
					return txt->str;
			}
		}
	}

	// 2. Native Ollama /api/chat: message.content
	if (const JsonValue * msg = root.get("message"))
	{
		if (const JsonValue * content = msg->get("content"))
		{
			if (content->type == JsonValue::String && !content->str.empty())
				return content->str;
		}
	}

	// 3. Anthropic /v1/messages: content[*] where type == "text"
	if (const JsonValue * content = root.get("content"))
	{
		if (content->type == JsonValue::Array)
		{
			std::string text;
			for (const JsonValue & block : content->arr)
			{
				const JsonValue * blockType = block.get("type");
				if (blockType && blockType->type == JsonValue::String && blockType->str != "text")
					continue;
				if (const JsonValue * t = block.get("text"))
				{
					if (t->type == JsonValue::String)
						append_block(text, t->str);
				}
			}
			if (!text.empty())
				return text;
		}
		else if (content->type == JsonValue::String && !content->str.empty())
		{
			return content->str;
		}
	}

	// 4. Gemini :generateContent: candidates[0].content.parts[*].text
	if (const JsonValue * candidates = root.get("candidates"))
	{
		if (const JsonValue * first = candidates->at(0))
		{
			if (const JsonValue * content = first->get("content"))
			{
				if (const JsonValue * parts = content->get("parts"))
				{
					if (parts->type == JsonValue::Array)
					{
						std::string text;
						for (const JsonValue & part : parts->arr)
						{
							if (const JsonValue * t = part.get("text"))
							{
								if (t->type == JsonValue::String)
									append_block(text, t->str);
							}
						}
						if (!text.empty())
							return text;
					}
				}
			}
		}
	}

	// 5. Fallback: top-level "response" (Ollama /api/generate) or "text"
	if (const JsonValue * resp = root.get("response"))
	{
		if (resp->type == JsonValue::String && !resp->str.empty())
			return resp->str;
	}
	if (const JsonValue * txt = root.get("text"))
	{
		if (txt->type == JsonValue::String && !txt->str.empty())
			return txt->str;
	}
	return std::string();
}

std::string sanitize_snippet(const std::string & raw)
{
	std::string out;
	const std::size_t kMaxSnippet = 160;
	out.reserve(kMaxSnippet);
	bool lastSpace = true;
	for (unsigned char c : raw)
	{
		if (out.size() >= kMaxSnippet)
			break;
		if (c == '\r' || c == '\n' || c == '\t' || c == ' ')
		{
			if (!lastSpace)
			{
				out.push_back(' ');
				lastSpace = true;
			}
		}
		else if (c >= 0x20 && c != 0x7F)
		{
			out.push_back(static_cast<char>(c));
			lastSpace = false;
		}
	}
	while (!out.empty() && out.back() == ' ')
		out.pop_back();
	return out;
}

std::string provider_key(std::string provider)
{
	for (char & c : provider)
	{
		if (c >= 'A' && c <= 'Z')
			c = static_cast<char>(c - 'A' + 'a');
	}
	return provider;
}

std::string default_endpoint(const ABI_LLM_Settings & settings)
{
	const std::string provider = provider_key(settings.provider);
	if (provider == "openai")
		return "https://api.openai.com/v1/chat/completions";
	if (provider == "mistral")
		return "https://api.mistral.ai/v1/chat/completions";
	if (provider == "anthropic")
		return "https://api.anthropic.com/v1/messages";
	if (provider == "gemini")
	{
		std::string url = "https://generativelanguage.googleapis.com/v1beta/models/";
		url += url_encode_segment(settings.model.empty() ? std::string("gemini-2.0-flash") : settings.model);
		url += ":generateContent";
		return url;
	}
	if (provider == "llama.cpp" || provider == "llamacpp")
		return "http://127.0.0.1:8080/v1/chat/completions";
	return "http://127.0.0.1:11434/v1/chat/completions";
}

std::string request_body(const ABI_LLM_Settings & settings,
			 const std::vector<ABI_LLM_Turn> & history,
			 const std::string & user,
			 bool stream)
{
	const std::string provider = provider_key(settings.provider);
	const std::string model = json_escape(settings.model);
	const std::string content = json_escape(user);
	const std::string system = json_escape(
		"You are a writing assistant in AbiWord. "
		"Reply in the same language as the user's request, returning only the text to insert into the document.");
	const char * streamFlag = stream ? "true" : "false";
	if (provider == "anthropic")
	{
		std::string body = std::string("{\"model\":\"") + model
			+ "\",\"max_tokens\":4096";
		if (stream)
			body += ",\"stream\":true";
		body += ",\"system\":\"" + system + "\",\"messages\":[";
		bool first = true;
		for (const ABI_LLM_Turn & turn : history)
		{
			if (turn.content.empty())
				continue;
			const char * role = (turn.role == "assistant") ? "assistant" : "user";
			if (!first)
				body += ',';
			body += std::string("{\"role\":\"") + role + "\",\"content\":\"" + json_escape(turn.content) + "\"}";
			first = false;
		}
		if (!first)
			body += ',';
		body += "{\"role\":\"user\",\"content\":\"" + content + "\"}]}";
		return body;
	}
	if (provider == "gemini")
	{
		std::string body = std::string("{\"system_instruction\":{\"parts\":[{\"text\":\"") + system
			+ "\"}]},\"contents\":[";
		bool first = true;
		for (const ABI_LLM_Turn & turn : history)
		{
			if (turn.content.empty())
				continue;
			const char * role = (turn.role == "assistant") ? "model" : "user";
			if (!first)
				body += ',';
			body += std::string("{\"role\":\"") + role + "\",\"parts\":[{\"text\":\"" + json_escape(turn.content) + "\"}]}";
			first = false;
		}
		if (!first)
			body += ',';
		if (history.empty())
			body += "{\"parts\":[{\"text\":\"" + content + "\"}]}]}";
		else
			body += "{\"role\":\"user\",\"parts\":[{\"text\":\"" + content + "\"}]}]}";
		return body;
	}
	std::string body = std::string("{\"model\":\"") + model
		+ "\",\"stream\":" + streamFlag + ",\"messages\":[{\"role\":\"system\",\"content\":\"" + system + "\"}";
	for (const ABI_LLM_Turn & turn : history)
	{
		if (turn.content.empty())
			continue;
		const char * role = (turn.role == "assistant") ? "assistant" : "user";
		body += std::string(",{\"role\":\"") + role + "\",\"content\":\"" + json_escape(turn.content) + "\"}";
	}
	body += ",{\"role\":\"user\",\"content\":\"" + content + "\"}]}";
	return body;
}

struct WriteBuffer
{
	std::string * out;
	bool tooLarge;
};

struct StreamState
{
	std::string raw;
	std::string lineBuf;
	std::string accumulated;
	bool sawSSE;
	bool tooLarge;
	ABI_LLM_StreamCallback onDelta;
	void * userdata;
};

void process_sse_line(StreamState & st, const std::string & line)
{
	std::string trimmed = line;
	if (!trimmed.empty() && trimmed.back() == '\r')
		trimmed.pop_back();
	if (trimmed.compare(0, 5, "data:") != 0)
		return;
	st.sawSSE = true;
	std::size_t pos = 5;
	while (pos < trimmed.size() && trimmed[pos] == ' ')
		++pos;
	const std::string payload = trimmed.substr(pos);
	if (payload.empty() || payload == "[DONE]")
		return;
	const std::string delta = abi_llm_extract_sse_delta(payload);
	if (!delta.empty())
	{
		st.accumulated += delta;
		if (st.onDelta)
			st.onDelta(delta, st.userdata);
	}
}

size_t curl_write_stream(char * ptr, size_t size, size_t nmemb, void * userdata)
{
	const size_t bytes = size * nmemb;
	auto * st = static_cast<StreamState *>(userdata);
	const size_t kMaxResponseBytes = 4 * 1024 * 1024;
	if (!st || bytes > kMaxResponseBytes || st->raw.size() > kMaxResponseBytes - bytes)
	{
		if (st)
			st->tooLarge = true;
		return 0;
	}
	st->raw.append(ptr, bytes);
	st->lineBuf.append(ptr, bytes);
	std::size_t nl = std::string::npos;
	while ((nl = st->lineBuf.find('\n')) != std::string::npos)
	{
		const std::string line = st->lineBuf.substr(0, nl);
		st->lineBuf.erase(0, nl + 1);
		process_sse_line(*st, line);
	}
	return bytes;
}

size_t curl_write(char * ptr, size_t size, size_t nmemb, void * userdata)
{
	const size_t bytes = size * nmemb;
	auto * wb = static_cast<WriteBuffer *>(userdata);
	const size_t kMaxResponseBytes = 4 * 1024 * 1024;
	if (!wb || !wb->out || bytes > kMaxResponseBytes || wb->out->size() > kMaxResponseBytes - bytes)
	{
		if (wb)
			wb->tooLarge = true;
		return 0;
	}
	wb->out->append(ptr, bytes);
	return bytes;
}

std::string sanitize_header_value(const std::string & value)
{
	std::string clean;
	clean.reserve(value.size());
	for (unsigned char c : value)
	{
		if (c >= 0x20 && c != 0x7F)
			clean.push_back(static_cast<char>(c));
	}
	std::size_t start = 0;
	while (start < clean.size() && (clean[start] == ' ' || clean[start] == '\t'))
		++start;
	std::size_t end = clean.size();
	while (end > start && (clean[end - 1] == ' ' || clean[end - 1] == '\t'))
		--end;
	return clean.substr(start, end - start);
}

bool append_header(struct curl_slist *& headers, const char * line)
{
	struct curl_slist * next = curl_slist_append(headers, line);
	if (!next)
		return false;
	headers = next;
	return true;
}

int curl_abort(void * userdata, curl_off_t, curl_off_t, curl_off_t, curl_off_t)
{
	auto * abort = static_cast<std::atomic<bool> *>(userdata);
	return abort && abort->load() ? 1 : 0;
}

} // namespace

std::atomic<bool> abi_llm_stop_requested{false};

void abi_llm_apply_defaults(ABI_LLM_Settings & settings)
{
	if (settings.provider.empty())
		settings.provider = "ollama";
	if (settings.model.empty())
	{
		const std::string provider = provider_key(settings.provider);
		if (provider == "openai")
			settings.model = "gpt-4o-mini";
		else if (provider == "mistral")
			settings.model = "mistral-small-latest";
		else if (provider == "anthropic")
			settings.model = "claude-3-5-haiku-latest";
		else if (provider == "gemini")
			settings.model = "gemini-2.0-flash";
		else if (provider == "llama.cpp" || provider == "llamacpp")
			settings.model = "local-model";
		else
			settings.model = "llama3.2";
	}
	if (settings.endpoint.empty())
		settings.endpoint = default_endpoint(settings);
	if (settings.prompt.empty())
		settings.prompt = "Reponds a la demande en tenant compte du document.";
}

std::string abi_llm_request_url(const ABI_LLM_Settings & incoming)
{
	ABI_LLM_Settings settings = incoming;
	abi_llm_apply_defaults(settings);
	std::string url = settings.endpoint;
	const std::string provider = provider_key(settings.provider);
	if (provider == "gemini"
		&& url.find("generativelanguage.googleapis.com") != std::string::npos)
	{
		const std::string wanted = std::string("models/") + url_encode_segment(settings.model) + ":generateContent";
		if (url.find(wanted) == std::string::npos)
			url = default_endpoint(settings);
	}
	// Never append ?key=... to the URL: Gemini authenticates via the
	// x-goog-api-key header, keeping the secret out of proxy/HTTP logs.
	secure_wipe(settings.apiKey);
	return url;
}

std::string abi_llm_request_json_with_history(const ABI_LLM_Settings & incoming,
					      const std::vector<ABI_LLM_Turn> & history,
					      const std::string & documentText)
{
	ABI_LLM_Settings settings = incoming;
	abi_llm_apply_defaults(settings);
	std::string user = settings.prompt;
	if (!documentText.empty())
	{
		user += "\n\n";
		user += documentText;
	}
	secure_wipe(settings.apiKey);
	return request_body(settings, history, user, false);
}

std::string abi_llm_request_json(const ABI_LLM_Settings & incoming, const std::string & documentText)
{
	return abi_llm_request_json_with_history(incoming, std::vector<ABI_LLM_Turn>(), documentText);
}

std::string abi_llm_stream_request_url(const ABI_LLM_Settings & incoming)
{
	std::string url = abi_llm_request_url(incoming);
	const std::string provider = provider_key(incoming.provider);
	if (provider == "gemini")
	{
		const std::size_t pos = url.find(":generateContent");
		if (pos != std::string::npos)
		{
			url.replace(pos, std::strlen(":generateContent"), ":streamGenerateContent");
			if (url.find("alt=sse") == std::string::npos)
				url += (url.find('?') == std::string::npos) ? "?alt=sse" : "&alt=sse";
		}
	}
	return url;
}

std::string abi_llm_stream_request_json_with_history(const ABI_LLM_Settings & incoming,
						     const std::vector<ABI_LLM_Turn> & history,
						     const std::string & documentText)
{
	ABI_LLM_Settings settings = incoming;
	abi_llm_apply_defaults(settings);
	std::string user = settings.prompt;
	if (!documentText.empty())
	{
		user += "\n\n";
		user += documentText;
	}
	secure_wipe(settings.apiKey);
	return request_body(settings, history, user, true);
}

std::string abi_llm_stream_request_json(const ABI_LLM_Settings & incoming, const std::string & documentText)
{
	return abi_llm_stream_request_json_with_history(incoming, std::vector<ABI_LLM_Turn>(), documentText);
}

std::vector<std::string> abi_llm_parse_ollama_tags(const std::string & json)
{
	std::vector<std::string> models;
	JsonValue root;
	if (json.empty() || !parse_json(json, root))
		return models;
	const JsonValue * arr = root.get("models");
	if (!arr || arr->type != JsonValue::Array)
		return models;
	for (const JsonValue & item : arr->arr)
	{
		const JsonValue * name = item.get("name");
		if (!name || name->type != JsonValue::String || name->str.empty())
			name = item.get("model");
		if (name && name->type == JsonValue::String && !name->str.empty())
			models.push_back(name->str);
	}
	return models;
}

std::vector<std::string> abi_llm_parse_openai_models(const std::string & json)
{
	std::vector<std::string> models;
	JsonValue root;
	if (json.empty() || !parse_json(json, root))
		return models;
	const JsonValue * arr = root.get("data");
	if (!arr || arr->type != JsonValue::Array)
		return models;
	for (const JsonValue & item : arr->arr)
	{
		const JsonValue * id = item.get("id");
		if (id && id->type == JsonValue::String && !id->str.empty())
			models.push_back(id->str);
	}
	return models;
}

std::vector<ABI_LLM_LocalModel> abi_llm_detect_local_models(long timeoutMs)
{
	std::vector<ABI_LLM_LocalModel> found;
	if (timeoutMs <= 0)
		timeoutMs = 600;

	auto probeGet = [timeoutMs](const char * url, std::string & out) -> bool {
		out.clear();
		if (!ensure_curl_global_init())
			return false;
		CURL * curl = curl_easy_init();
		if (!curl)
			return false;
		WriteBuffer wb{&out, false};
		curl_easy_setopt(curl, CURLOPT_URL, url);
		curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, curl_write);
		curl_easy_setopt(curl, CURLOPT_WRITEDATA, &wb);
		curl_easy_setopt(curl, CURLOPT_USERAGENT, "AbiWord-LLM");
		curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT_MS, timeoutMs);
		curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS, timeoutMs);
		curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
		curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 0L);
#ifdef CURLOPT_PROTOCOLS_STR
		curl_easy_setopt(curl, CURLOPT_PROTOCOLS_STR, "http");
#elif defined(CURLOPT_PROTOCOLS)
		curl_easy_setopt(curl, CURLOPT_PROTOCOLS, CURLPROTO_HTTP);
#endif
		const CURLcode code = curl_easy_perform(curl);
		long status = 0;
		curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
		curl_easy_cleanup(curl);
		return code == CURLE_OK && !wb.tooLarge && status >= 200 && status < 300;
	};

	std::string body;
	if (probeGet("http://127.0.0.1:11434/api/tags", body))
	{
		for (const std::string & name : abi_llm_parse_ollama_tags(body))
		{
			found.push_back(ABI_LLM_LocalModel{
				"ollama",
				"http://127.0.0.1:11434/v1/chat/completions",
				name
			});
		}
	}
	if (probeGet("http://127.0.0.1:8080/v1/models", body))
	{
		for (const std::string & id : abi_llm_parse_openai_models(body))
		{
			found.push_back(ABI_LLM_LocalModel{
				"llama.cpp",
				"http://127.0.0.1:8080/v1/chat/completions",
				id
			});
		}
	}
	return found;
}

std::string abi_llm_extract_sse_delta(const std::string & jsonPayload)
{
	JsonValue root;
	if (jsonPayload.empty() || !parse_json(jsonPayload, root))
		return std::string();

	// 1. OpenAI / Ollama / Mistral streaming: choices[0].delta.content
	if (const JsonValue * choices = root.get("choices"))
	{
		if (const JsonValue * first = choices->at(0))
		{
			if (const JsonValue * delta = first->get("delta"))
			{
				if (const JsonValue * content = delta->get("content"))
				{
					if (content->type == JsonValue::String)
						return content->str;
				}
			}
		}
	}

	// 2. Anthropic streaming: delta.text (content_block_delta)
	if (const JsonValue * delta = root.get("delta"))
	{
		if (const JsonValue * text = delta->get("text"))
		{
			if (text->type == JsonValue::String)
				return text->str;
		}
	}

	// 3. Gemini streaming: candidates[0].content.parts[*].text
	if (const JsonValue * candidates = root.get("candidates"))
	{
		if (const JsonValue * first = candidates->at(0))
		{
			if (const JsonValue * content = first->get("content"))
			{
				if (const JsonValue * parts = content->get("parts"))
				{
					if (parts->type == JsonValue::Array)
					{
						std::string out;
						for (const JsonValue & part : parts->arr)
						{
							if (const JsonValue * t = part.get("text"))
							{
								if (t->type == JsonValue::String)
									out += t->str;
							}
						}
						if (!out.empty())
							return out;
					}
				}
			}
		}
	}

	return std::string();
}

ABI_LLM_Result abi_llm_interpret(long status, const std::string & response)
{
	ABI_LLM_Result result;
	result.ok = false;

	JsonValue root;
	const bool validJson = !response.empty() && parse_json(response, root);

	if (status < 200 || status >= 300)
	{
		std::string message = validJson ? extract_error_message(root) : std::string();
		if (message.empty())
			message = sanitize_snippet(response);
		if (message.empty())
			message = "Le modele n'a pas renvoye de texte.";
		char buf[32];
		std::snprintf(buf, sizeof(buf), "HTTP %ld : ", status);
		message.insert(0, buf);
		result.error = message;
		return result;
	}

	if (!validJson)
	{
		result.error = "Reponse JSON invalide ou tronquee.";
		return result;
	}

	std::string refusal;
	std::string text = extract_answer_text(root, refusal);
	if (text.empty())
	{
		std::string message = !refusal.empty() ? refusal : extract_error_message(root);
		if (message.empty())
			message = "Le modele n'a pas renvoye de texte.";
		result.error = message;
		return result;
	}

	result.ok = true;
	result.text = text;
	return result;
}

bool abi_llm_url_allowed(const std::string & url)
{
	std::string lower = url;
	for (char & c : lower)
		c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
	if (lower.compare(0, 8, "https://") == 0)
		return true;
	if (lower.compare(0, 7, "http://") != 0)
		return false;
	std::string rest = lower.substr(7);
	// Reject userinfo ('@'), backslash, whitespace, or control chars in the authority
	// so URLs like http://127.0.0.1:80@evil.example/v1 cannot bypass the localhost check.
	const std::string::size_type authEnd = rest.find_first_of("/?#");
	const std::string authority = (authEnd == std::string::npos) ? rest : rest.substr(0, authEnd);
	if (authority.empty() || authority.find('@') != std::string::npos || authority.find('\\') != std::string::npos)
		return false;
	for (unsigned char c : authority)
	{
		if (c <= 0x20 || c >= 0x7f)
			return false;
	}
	std::string host;
	if (authority[0] == '[')
	{
		const std::string::size_type end = authority.find(']');
		if (end == std::string::npos)
			return false;
		if (end + 1 < authority.size() && authority[end + 1] != ':')
			return false;
		host = authority.substr(0, end + 1);
	}
	else
	{
		const std::string::size_type colon = authority.find(':');
		host = (colon == std::string::npos) ? authority : authority.substr(0, colon);
	}
	return host == "localhost" || host == "127.0.0.1" || host == "::1" || host == "[::1]";
}

ABI_LLM_Result abi_llm_complete(const ABI_LLM_Settings & incoming, const std::string & documentText)
{
	ABI_LLM_Result result;
	result.ok = false;
	ABI_LLM_Settings settings = incoming;
	abi_llm_apply_defaults(settings);
	settings.apiKey = sanitize_header_value(settings.apiKey);
	const std::string provider = provider_key(settings.provider);
	const std::string url = abi_llm_request_url(settings);
	if (!abi_llm_url_allowed(url))
	{
		secure_wipe(settings.apiKey);
		result.error = "Seules les adresses HTTPS, ou HTTP locales, sont autorisees.";
		return result;
	}
	const std::string body = abi_llm_request_json(settings, documentText);
	std::string response;
	WriteBuffer wb{&response, false};
	char errorBuffer[CURL_ERROR_SIZE];
	errorBuffer[0] = '\0';

	CURL * curl = ensure_curl_global_init() ? curl_easy_init() : nullptr;
	if (!curl)
	{
		secure_wipe(settings.apiKey);
		result.error = "libcurl n'a pas pu demarrer.";
		return result;
	}

	struct curl_slist * headers = nullptr;
	bool headersOk = append_header(headers, "Content-Type: application/json")
		&& append_header(headers, "Expect:");
	std::string auth;
	std::string anthropicKey;
	std::string geminiKey;
	if (headersOk && provider == "anthropic")
	{
		headersOk = append_header(headers, "anthropic-version: 2023-06-01");
		if (headersOk && !settings.apiKey.empty())
		{
			anthropicKey = "x-api-key: " + settings.apiKey;
			headersOk = append_header(headers, anthropicKey.c_str());
		}
	}
	else if (headersOk && provider == "gemini")
	{
		if (!settings.apiKey.empty())
		{
			geminiKey = "x-goog-api-key: " + settings.apiKey;
			headersOk = append_header(headers, geminiKey.c_str());
		}
	}
	else if (headersOk && !settings.apiKey.empty())
	{
		auth = "Authorization: Bearer " + settings.apiKey;
		headersOk = append_header(headers, auth.c_str());
	}

	if (!headersOk)
	{
		curl_slist_free_all(headers);
		curl_easy_cleanup(curl);
		secure_wipe(auth);
		secure_wipe(anthropicKey);
		secure_wipe(geminiKey);
		secure_wipe(settings.apiKey);
		result.error = "Allocation des en-tetes HTTP impossible.";
		return result;
	}

	curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
	curl_easy_setopt(curl, CURLOPT_POST, 1L);
	curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body.c_str());
	curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE_LARGE, static_cast<curl_off_t>(body.size()));
	curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
	curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, curl_write);
	curl_easy_setopt(curl, CURLOPT_WRITEDATA, &wb);
	curl_easy_setopt(curl, CURLOPT_ERRORBUFFER, errorBuffer);
	curl_easy_setopt(curl, CURLOPT_USERAGENT, "AbiWord-LLM");
	curl_easy_setopt(curl, CURLOPT_TIMEOUT, 120L);
	curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 15L);
	curl_easy_setopt(curl, CURLOPT_LOW_SPEED_LIMIT, 1L);
	curl_easy_setopt(curl, CURLOPT_LOW_SPEED_TIME, 60L);
	curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
	curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 0L);
	curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
	curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);
	curl_easy_setopt(curl, CURLOPT_SSLVERSION, CURL_SSLVERSION_TLSv1_2);
#ifdef CURLOPT_PROTOCOLS_STR
	curl_easy_setopt(curl, CURLOPT_PROTOCOLS_STR, "http,https");
#elif defined(CURLOPT_PROTOCOLS)
	curl_easy_setopt(curl, CURLOPT_PROTOCOLS, CURLPROTO_HTTP | CURLPROTO_HTTPS);
#endif
#if defined(_WIN32) && defined(CURLSSLOPT_NATIVE_CA)
	curl_easy_setopt(curl, CURLOPT_SSL_OPTIONS, CURLSSLOPT_NATIVE_CA);
#endif
	curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
	curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, curl_abort);
	curl_easy_setopt(curl, CURLOPT_XFERINFODATA, &abi_llm_stop_requested);

	const CURLcode code = curl_easy_perform(curl);
	long status = 0;
	curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
	curl_slist_free_all(headers);
	curl_easy_cleanup(curl);
	secure_wipe(auth);
	secure_wipe(anthropicKey);
	secure_wipe(geminiKey);
	secure_wipe(settings.apiKey);

	if (abi_llm_stop_requested)
	{
		result.error = "Requete interrompue.";
		return result;
	}
	if (wb.tooLarge)
	{
		result.error = "Reponse trop volumineuse (> 4 Mo).";
		return result;
	}
	if (code != CURLE_OK)
	{
		result.error = errorBuffer[0] ? errorBuffer : curl_easy_strerror(code);
		return result;
	}

	return abi_llm_interpret(status, response);
}

ABI_LLM_Result abi_llm_complete_stream_with_history(const ABI_LLM_Settings & incoming,
						    const std::vector<ABI_LLM_Turn> & history,
						    const std::string & documentText,
						    ABI_LLM_StreamCallback onDelta,
						    void * userdata)
{
	ABI_LLM_Result result;
	result.ok = false;
	ABI_LLM_Settings settings = incoming;
	abi_llm_apply_defaults(settings);
	settings.apiKey = sanitize_header_value(settings.apiKey);
	const std::string provider = provider_key(settings.provider);
	const std::string url = abi_llm_stream_request_url(settings);
	if (!abi_llm_url_allowed(url))
	{
		secure_wipe(settings.apiKey);
		result.error = "Seules les adresses HTTPS, ou HTTP locales, sont autorisees.";
		return result;
	}
	const std::string body = abi_llm_stream_request_json_with_history(settings, history, documentText);

	StreamState st;
	st.sawSSE = false;
	st.tooLarge = false;
	st.onDelta = onDelta;
	st.userdata = userdata;
	char errorBuffer[CURL_ERROR_SIZE];
	errorBuffer[0] = '\0';

	CURL * curl = ensure_curl_global_init() ? curl_easy_init() : nullptr;
	if (!curl)
	{
		secure_wipe(settings.apiKey);
		result.error = "libcurl n'a pas pu demarrer.";
		return result;
	}

	struct curl_slist * headers = nullptr;
	bool headersOk = append_header(headers, "Content-Type: application/json")
		&& append_header(headers, "Accept: text/event-stream, application/json")
		&& append_header(headers, "Expect:");
	std::string auth;
	std::string anthropicKey;
	std::string geminiKey;
	if (headersOk && provider == "anthropic")
	{
		headersOk = append_header(headers, "anthropic-version: 2023-06-01");
		if (headersOk && !settings.apiKey.empty())
		{
			anthropicKey = "x-api-key: " + settings.apiKey;
			headersOk = append_header(headers, anthropicKey.c_str());
		}
	}
	else if (headersOk && provider == "gemini")
	{
		if (!settings.apiKey.empty())
		{
			geminiKey = "x-goog-api-key: " + settings.apiKey;
			headersOk = append_header(headers, geminiKey.c_str());
		}
	}
	else if (headersOk && !settings.apiKey.empty())
	{
		auth = "Authorization: Bearer " + settings.apiKey;
		headersOk = append_header(headers, auth.c_str());
	}

	if (!headersOk)
	{
		curl_slist_free_all(headers);
		curl_easy_cleanup(curl);
		secure_wipe(auth);
		secure_wipe(anthropicKey);
		secure_wipe(geminiKey);
		secure_wipe(settings.apiKey);
		result.error = "Allocation des en-tetes HTTP impossible.";
		return result;
	}

	curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
	curl_easy_setopt(curl, CURLOPT_POST, 1L);
	curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body.c_str());
	curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE_LARGE, static_cast<curl_off_t>(body.size()));
	curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
	curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, curl_write_stream);
	curl_easy_setopt(curl, CURLOPT_WRITEDATA, &st);
	curl_easy_setopt(curl, CURLOPT_ERRORBUFFER, errorBuffer);
	curl_easy_setopt(curl, CURLOPT_USERAGENT, "AbiWord-LLM");
	curl_easy_setopt(curl, CURLOPT_TIMEOUT, 120L);
	curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 15L);
	curl_easy_setopt(curl, CURLOPT_LOW_SPEED_LIMIT, 1L);
	curl_easy_setopt(curl, CURLOPT_LOW_SPEED_TIME, 60L);
	curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
	curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 0L);
	curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
	curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);
	curl_easy_setopt(curl, CURLOPT_SSLVERSION, CURL_SSLVERSION_TLSv1_2);
#ifdef CURLOPT_PROTOCOLS_STR
	curl_easy_setopt(curl, CURLOPT_PROTOCOLS_STR, "http,https");
#elif defined(CURLOPT_PROTOCOLS)
	curl_easy_setopt(curl, CURLOPT_PROTOCOLS, CURLPROTO_HTTP | CURLPROTO_HTTPS);
#endif
#if defined(_WIN32) && defined(CURLSSLOPT_NATIVE_CA)
	curl_easy_setopt(curl, CURLOPT_SSL_OPTIONS, CURLSSLOPT_NATIVE_CA);
#endif
	curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
	curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, curl_abort);
	curl_easy_setopt(curl, CURLOPT_XFERINFODATA, &abi_llm_stop_requested);

	const CURLcode code = curl_easy_perform(curl);
	long status = 0;
	curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
	curl_slist_free_all(headers);
	curl_easy_cleanup(curl);
	secure_wipe(auth);
	secure_wipe(anthropicKey);
	secure_wipe(geminiKey);
	secure_wipe(settings.apiKey);

	if (!st.lineBuf.empty())
		process_sse_line(st, st.lineBuf);

	if (abi_llm_stop_requested)
	{
		result.error = "Requete interrompue.";
		return result;
	}
	if (st.tooLarge)
	{
		result.error = "Reponse trop volumineuse (> 4 Mo).";
		return result;
	}
	if (code != CURLE_OK)
	{
		result.error = errorBuffer[0] ? errorBuffer : curl_easy_strerror(code);
		return result;
	}
	if (status >= 200 && status < 300 && st.sawSSE && !st.accumulated.empty())
	{
		result.ok = true;
		result.text = st.accumulated;
		return result;
	}
	return abi_llm_interpret(status, st.raw);
}

ABI_LLM_Result abi_llm_complete_stream(const ABI_LLM_Settings & incoming,
				       const std::string & documentText,
				       ABI_LLM_StreamCallback onDelta,
				       void * userdata)
{
	return abi_llm_complete_stream_with_history(
		incoming, std::vector<ABI_LLM_Turn>(), documentText, onDelta, userdata);
}
