// Stands in for the native library where it isn't in Source/ThirdParty/UplinkLibrary/<platform> yet
// (UPLINK_HAS_LIBRARY 0): every call fails with UPLINK_ERR_UNSUPPORTED, so a project builds and opens before it is put in.
// Generated from uplink.h: keep in step with it.

#include "UplinkLib.h"

#if !UPLINK_HAS_LIBRARY

#include <string.h>

static const char* const GUplinkMissing = "the native library isn't in the plugin's Source/ThirdParty/UplinkLibrary/<platform> (see TESTING.md)";

extern "C" {

uint32_t uplink_abi_version(void) { return 0; }
const char* uplink_last_error(void) { return GUplinkMissing; }
uplink_result uplink_keys_generate(char *out, size_t out_len) { return UPLINK_ERR_UNSUPPORTED; }
uplink_result uplink_keys_id(const char *secret_hex, char *out, size_t out_len) { return UPLINK_ERR_UNSUPPORTED; }
uplink_result uplink_client_new(const char *secret_hex, const char *device, uplink_client **out) { return UPLINK_ERR_UNSUPPORTED; }
void uplink_client_free(uplink_client *client) { }
const char* uplink_client_id(const uplink_client *client) { return ""; }
uplink_result uplink_connect(uplink_client *client, const char *url) { return UPLINK_ERR_UNSUPPORTED; }
int uplink_connected(const uplink_client *client) { return 0; }
int uplink_poll(uplink_client *client, uplink_event *out) { return 0; }
uplink_result uplink_space_create(uplink_client *client, const char *title, uint32_t kind, const char *name, uplink_space *out) { return UPLINK_ERR_UNSUPPORTED; }
uplink_result uplink_space_join(uplink_client *client, const char *link, const char *name, uplink_space *out) { return UPLINK_ERR_UNSUPPORTED; }
uplink_result uplink_space_leave(uplink_client *client, uplink_space space) { return UPLINK_ERR_UNSUPPORTED; }
uplink_result uplink_space_link(uplink_client *client, uplink_space space, char *out, size_t out_len, size_t *needed) { return UPLINK_ERR_UNSUPPORTED; }
uplink_result uplink_set_name(uplink_client *client, uplink_space space, const char *name) { return UPLINK_ERR_UNSUPPORTED; }
uplink_result uplink_send(uplink_client *client, uplink_space space, const char *text, const char *reply_to) { return UPLINK_ERR_UNSUPPORTED; }
uplink_result uplink_edit(uplink_client *client, uplink_space space, const char *message_id, const char *text) { return UPLINK_ERR_UNSUPPORTED; }
uplink_result uplink_delete(uplink_client *client, uplink_space space, const char *message_id) { return UPLINK_ERR_UNSUPPORTED; }
uplink_result uplink_typing(uplink_client *client, uplink_space space, int on) { return UPLINK_ERR_UNSUPPORTED; }
int uplink_may_review(uplink_client *client, uplink_space space) { return 0; }
uplink_result uplink_approve(uplink_client *client, uplink_space space, const char *message_id) { return UPLINK_ERR_UNSUPPORTED; }
size_t uplink_member_count(uplink_client *client, uplink_space space) { return 0; }
uplink_result uplink_member_at(uplink_client *client, uplink_space space, size_t index, uplink_member *out) { return UPLINK_ERR_UNSUPPORTED; }
uplink_result uplink_block(uplink_client *client, const char *member_id, int on) { return UPLINK_ERR_UNSUPPORTED; }
uplink_result uplink_mute_member(uplink_client *client, uplink_space space, const char *member_id, int on) { return UPLINK_ERR_UNSUPPORTED; }
uplink_result uplink_mute_for_everyone(uplink_client *client, uplink_space space, const char *member_id, int on) { return UPLINK_ERR_UNSUPPORTED; }
uplink_result uplink_ban(uplink_client *client, uplink_space space, const char *member_id, int on) { return UPLINK_ERR_UNSUPPORTED; }
uplink_result uplink_call_join(uplink_client *client, uplink_space space, int muted) { return UPLINK_ERR_UNSUPPORTED; }
uplink_result uplink_call_leave(uplink_client *client, uplink_space space) { return UPLINK_ERR_UNSUPPORTED; }
uplink_result uplink_call_set_muted(uplink_client *client, uplink_space space, int muted) { return UPLINK_ERR_UNSUPPORTED; }
uplink_result uplink_call_set_push_to_talk(uplink_client *client, uplink_space space, int on) { return UPLINK_ERR_UNSUPPORTED; }
uplink_result uplink_call_set_talk_key(uplink_client *client, uplink_space space, int down) { return UPLINK_ERR_UNSUPPORTED; }
int uplink_call_talking(uplink_client *client, uplink_space space, const char *member_id) { return 0; }
uplink_result uplink_call_push_microphone(uplink_client *client, uplink_space space, const float *samples, size_t frames, uint32_t rate) { return UPLINK_ERR_UNSUPPORTED; }
size_t uplink_call_pull_speaker(uplink_client *client, uplink_space space, const char *member_id, float *out, size_t frames, uint32_t rate) { if (out) memset(out, 0, frames * sizeof(float)); return 0; }
float uplink_call_speaker_level(uplink_client *client, uplink_space space, const char *member_id) { return 0.0f; }
uplink_result uplink_call_set_loopback(uplink_client *client, uplink_space space, int on) { return UPLINK_ERR_UNSUPPORTED; }
}

#endif
