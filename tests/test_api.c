#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "../src/api.h"
#include "../src/chat.h"

static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, msg); fails++; } } while(0)

int main(void)
{
    chat_t c;
    char err[256];
    char path[512];
    snprintf(path, sizeof path, "%s/tmp/piki-test-api-XXXXXX", getenv("PREFIX"));
    int fd = mkstemp(path);
    if (fd < 0) { fprintf(stderr, "mkstemp fail\n"); return 1; }
    close(fd);

    chat_init(&c);
    chat_set_system(&c, "sys prompt");
    chat_add(&c, "user", "hello");
    chat_add(&c, "assistant", "world **bold**");

    if (chat_export_md(&c, path, err, sizeof err) != 0) {
        fprintf(stderr, "export fail: %s\n", err);
        fails++;
    } else {
        FILE *f = fopen(path, "r");
        if (!f) { fprintf(stderr, "open fail %s\n", path); fails++; }
        else {
            char buf[4096];
            size_t n = fread(buf, 1, sizeof buf - 1, f);
            buf[n] = '\0';
            fclose(f);
            CHECK(strstr(buf, "# System") != NULL, "has system header");
            CHECK(strstr(buf, "## user") != NULL, "has user header");
            CHECK(strstr(buf, "## assistant") != NULL, "has assistant header");
            CHECK(strstr(buf, "hello") != NULL, "has hello");
            CHECK(strstr(buf, "world") != NULL, "has world");
        }
    }
    unlink(path);
    chat_free(&c);

    /* empty chat export */
    snprintf(path, sizeof path, "%s/tmp/piki-test-api-XXXXXX", getenv("PREFIX"));
    fd = mkstemp(path);
    if (fd < 0) { perror("mkstemp2"); return 1; }
    close(fd);
    chat_init(&c);
    if (chat_export_md(&c, path, err, sizeof err) != 0) {
        fprintf(stderr, "empty export fail: %s\n", err);
        fails++;
    }
    unlink(path);
    chat_free(&c);

    /* --- api_responses_parse ------------------------------------------ */
    {
        buf_t out, sources;
        token_usage u = {0};

        /* text + citations + usage; web_search_call items are skipped */
        buf_init(&out);
        buf_init(&sources);
        CHECK(api_responses_parse(
            "{\"output\":["
            "{\"type\":\"web_search_call\",\"status\":\"completed\"},"
            "{\"type\":\"message\",\"role\":\"assistant\",\"content\":["
            "{\"type\":\"output_text\",\"text\":\"hello \",\"annotations\":["
            "{\"type\":\"url_citation\",\"url\":\"https://a.com\","
            "\"title\":\"A\"}]},"
            "{\"type\":\"output_text\",\"text\":\"world\",\"annotations\":["
            "{\"type\":\"url_citation\",\"url\":\"https://a.com\","
            "\"title\":\"A\"},"
            "{\"type\":\"url_citation\",\"url\":\"https://b.com\","
            "\"title\":\"B\"}]}]}],"
            "\"usage\":{\"input_tokens\":11,\"output_tokens\":7,"
            "\"output_tokens_details\":{\"reasoning_tokens\":3}}}",
            &out, &sources, &u, err, sizeof err) == 0, "parse ok");
        CHECK(strcmp(out.data, "hello world") == 0, "joins output_text");
        CHECK(strstr(sources.data, "A <https://a.com>") != NULL,
              "has citation A");
        CHECK(strstr(sources.data, "B <https://b.com>") != NULL,
              "has citation B");
        {
            const char *first = strstr(sources.data, "https://a.com");

            CHECK(first && strstr(first + 1, "https://a.com") == NULL,
                  "citation A not duplicated");
        }
        CHECK(u.prompt_tokens == 11 && u.completion_tokens == 7,
              "usage mapped");
        CHECK(u.reasoning_tokens == 3,
              "Responses API reasoning usage mapped");
        CHECK(u.model[0] == '\0', "no model field leaves model empty");
        buf_free(&out);
        buf_free(&sources);

        /* the model the provider reports is kept (routers such as
         * openrouter/auto answer with the model they picked) */
        buf_init(&out);
        CHECK(api_responses_parse(
            "{\"model\":\"anthropic/claude-sonnet-4.5\",\"output\":["
            "{\"type\":\"message\",\"content\":["
            "{\"type\":\"output_text\",\"text\":\"hi\"}]}]}",
            &out, NULL, &u, err, sizeof err) == 0, "parse with model");
        CHECK(strcmp(u.model, "anthropic/claude-sonnet-4.5") == 0,
              "model reported");
        buf_free(&out);

        /* no output text -> error */
        buf_init(&out);
        CHECK(api_responses_parse(
            "{\"output\":[{\"type\":\"web_search_call\"}]}",
            &out, NULL, NULL, err, sizeof err) == -1, "no text is error");
        buf_free(&out);

        /* malformed json -> error */
        buf_init(&out);
        CHECK(api_responses_parse("{oops", &out, NULL, NULL,
                                  err, sizeof err) == -1,
              "malformed is error");
        buf_free(&out);
    }

    /* --- api_models_filter -------------------------------------------- */
    {
        const char *list = "anthropic/claude-sonnet-4.5\n"
                           "meta-llama/llama-3-8b:free\n"
                           "openrouter/auto\n"
                           "anthropic/claude-haiku-4.5\n";
        buf_t out;

        buf_init(&out);
        CHECK(api_models_filter(list, NULL, &out) == 4, "NULL keeps all");
        CHECK(strcmp(out.data, list) == 0, "unchanged with no terms");
        buf_reset(&out);
        CHECK(api_models_filter(list, "  ", &out) == 4, "blank keeps all");
        buf_reset(&out);
        CHECK(api_models_filter(list, "CLAUDE", &out) == 2,
              "case-insensitive match");
        CHECK(strcmp(out.data, "anthropic/claude-sonnet-4.5\n"
                               "anthropic/claude-haiku-4.5\n") == 0,
              "keeps matching lines in order");
        buf_reset(&out);
        CHECK(api_models_filter(list, "claude haiku", &out) == 1 &&
              strcmp(out.data, "anthropic/claude-haiku-4.5\n") == 0,
              "all words must match");
        buf_reset(&out);
        CHECK(api_models_filter(list, "gpt", &out) == 0 && out.len == 0,
              "no match is empty");
        buf_reset(&out);
        CHECK(api_models_filter("no-trailing-newline", ":", &out) == 0 &&
              api_models_filter("no-trailing-newline", "line", &out) == 1 &&
              strcmp(out.data, "no-trailing-newline\n") == 0,
              "last line without newline");
        buf_free(&out);
    }

    /* --- api_model_resolve -------------------------------------------- */
    {
        const char *list = "anthropic/claude-sonnet-4.5\n"
                           "openrouter/auto\n"
                           "openrouter/auto-beta\n"
                           "vendor-a/shared\n"
                           "vendor-b/shared\n";
        buf_t out;

        buf_init(&out);
        CHECK(api_model_resolve(list, "openrouter/auto", &out) ==
              API_MODEL_EXACT && out.len == 0, "exact id");
        CHECK(api_model_resolve(list, "auto-beta", &out) ==
              API_MODEL_FIXED &&
              strcmp(out.data, "openrouter/auto-beta") == 0,
              "missing vendor completed");
        buf_reset(&out);
        CHECK(api_model_resolve(list, "auto", &out) == API_MODEL_FIXED &&
              strcmp(out.data, "openrouter/auto") == 0,
              "suffix match is exact, not prefix");
        buf_reset(&out);
        CHECK(api_model_resolve(list, "shared", &out) == API_MODEL_UNKNOWN,
              "ambiguous vendor is not guessed");
        CHECK(strcmp(out.data, "vendor-a/shared\nvendor-b/shared\n") == 0,
              "ambiguous candidates suggested");
        buf_reset(&out);
        CHECK(api_model_resolve(list, "Claude", &out) == API_MODEL_UNKNOWN &&
              strcmp(out.data, "anthropic/claude-sonnet-4.5\n") == 0,
              "unknown suggests substring matches");
        buf_reset(&out);
        CHECK(api_model_resolve(list, "gpt-5", &out) == API_MODEL_UNKNOWN &&
              out.len == 0, "unknown without candidates");
        CHECK(api_model_resolve("", "x", &out) == API_MODEL_UNKNOWN &&
              api_model_resolve(NULL, "x", &out) == API_MODEL_UNKNOWN,
              "empty list");
        buf_free(&out);
    }

    if (fails) fprintf(stderr, "test_api: %d fails\n", fails);
    else printf("test_api: OK\n");
    return fails ? 1 : 0;
}
