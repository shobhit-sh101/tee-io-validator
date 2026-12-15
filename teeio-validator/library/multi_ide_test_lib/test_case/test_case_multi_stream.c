/**
 *  Copyright Notice:
 *  Copyright 2026 Intel. All rights reserved.
 *  License: BSD 3-Clause License.
 **/

#include <stdlib.h>
#include <stdio.h>

#include "hal/base.h"
#include "hal/library/debuglib.h"
#include "hal/library/requester/timelib.h"

#include "ide_test.h"
#include "helperlib.h"
#include "teeio_debug.h"
#include "pcie_ide_lib.h"
#include "multi_ide_test_internal.h"

extern int g_test_interval;
extern int g_test_rounds;

static multi_ide_test_group_context_t *get_group_context(void *test_context)
{
  ide_common_test_case_context_t *case_context = (ide_common_test_case_context_t *)test_context;
  TEEIO_ASSERT(case_context);
  TEEIO_ASSERT(case_context->signature == CASE_CONTEXT_SIGNATURE);

  multi_ide_test_group_context_t *group_context = case_context->group_context;
  TEEIO_ASSERT(group_context);
  TEEIO_ASSERT(group_context->common.signature == GROUP_CONTEXT_SIGNATURE);

  return group_context;
}

// record one assertion per stream which checks that the stream is active
static void check_streams_active(multi_ide_test_group_context_t *group_context, int case_class, int case_id,
                                 int assertion_id, const char *when)
{
  for(int i = 0; i < group_context->streams_cnt; i++) {
    multi_ide_stream_t *stream = &group_context->streams[i];
    bool active = multi_ide_is_stream_active(group_context, stream);
    teeio_record_assertion_result(case_class, case_id, assertion_id + i,
                                  IDE_COMMON_TEST_CASE_ASSERTION_TYPE_TEST,
                                  active ? TEEIO_TEST_RESULT_PASS : TEEIO_TEST_RESULT_FAILED,
                                  "%s is %s %s.", stream->name, active ? "active" : "not active", when);
  }
}

// Set up all streams in the order of the streams list
bool multi_ide_test_multi_stream_1_setup(void *test_context)
{
  return multi_ide_setup_all_streams(get_group_context(test_context));
}

// Check that all streams are active, wait for traffic and check again
void multi_ide_test_multi_stream_1_run(void *test_context)
{
  ide_common_test_case_context_t *case_context = (ide_common_test_case_context_t *)test_context;
  multi_ide_test_group_context_t *group_context = get_group_context(test_context);
  int case_class = case_context->test_case->class_id;
  int case_id = case_context->test_case->case_id;

  check_streams_active(group_context, case_class, case_id, 1, "after setup");

  for(int i = 0; i < group_context->streams_cnt; i++) {
    multi_ide_dump_stream(group_context, &group_context->streams[i]);
  }

  TEEIO_PRINT(("All IDE streams are set up. Run traffic and press any key to continue.\n"));
  getchar();

  check_streams_active(group_context, case_class, case_id, group_context->streams_cnt + 1, "after traffic");
}

// Tear down all streams in the order of the streams list
void multi_ide_test_multi_stream_1_teardown(void *test_context)
{
  ide_common_test_case_context_t *case_context = (ide_common_test_case_context_t *)test_context;
  multi_ide_test_group_context_t *group_context = get_group_context(test_context);
  int assertion_id = 2 * group_context->streams_cnt + 1;

  for(int i = 0; i < group_context->streams_cnt; i++) {
    multi_ide_stream_t *stream = &group_context->streams[i];
    bool active = stream->state == MULTI_IDE_STREAM_STATE_ACTIVE;
    bool insecure = multi_ide_teardown_stream(group_context, stream);

    if(active && case_context->action != IDE_COMMON_TEST_ACTION_SKIP) {
      teeio_record_assertion_result(case_context->test_case->class_id, case_context->test_case->case_id, assertion_id + i,
                                    IDE_COMMON_TEST_CASE_ASSERTION_TYPE_TEST,
                                    insecure ? TEEIO_TEST_RESULT_PASS : TEEIO_TEST_RESULT_FAILED,
                                    "%s is %s after teardown.", stream->name,
                                    insecure ? "in Insecure State" : "not in Insecure State");
    }
  }
}

// Set up all streams in the order of the streams list. At least 2 streams are needed.
bool multi_ide_test_multi_stream_2_setup(void *test_context)
{
  multi_ide_test_group_context_t *group_context = get_group_context(test_context);

  if(group_context->streams_cnt < 2) {
    TEEIO_DEBUG((TEEIO_DEBUG_INFO, "MultiStream.2 needs at least 2 streams in the streams list.\n"));
    return false;
  }

  return multi_ide_setup_all_streams(group_context);
}

// Tear down the streams one by one in list order and check that the other streams stay active
void multi_ide_test_multi_stream_2_run(void *test_context)
{
  ide_common_test_case_context_t *case_context = (ide_common_test_case_context_t *)test_context;
  multi_ide_test_group_context_t *group_context = get_group_context(test_context);
  int case_class = case_context->test_case->class_id;
  int case_id = case_context->test_case->case_id;
  int assertion_id = group_context->streams_cnt + 1;

  check_streams_active(group_context, case_class, case_id, 1, "after setup");

  for(int i = 0; i < group_context->streams_cnt; i++) {
    multi_ide_stream_t *stream = &group_context->streams[i];
    bool insecure = multi_ide_teardown_stream(group_context, stream);
    teeio_record_assertion_result(case_class, case_id, assertion_id++,
                                  IDE_COMMON_TEST_CASE_ASSERTION_TYPE_TEST,
                                  insecure ? TEEIO_TEST_RESULT_PASS : TEEIO_TEST_RESULT_FAILED,
                                  "%s is %s after teardown.", stream->name,
                                  insecure ? "in Insecure State" : "not in Insecure State");

    if(i == 0) {
      TEEIO_PRINT(("%s is torn down. Run traffic on the other streams and press any key to continue.\n", stream->name));
      getchar();
    }

    for(int j = i + 1; j < group_context->streams_cnt; j++) {
      multi_ide_stream_t *other = &group_context->streams[j];
      bool active = multi_ide_is_stream_active(group_context, other);
      teeio_record_assertion_result(case_class, case_id, assertion_id++,
                                    IDE_COMMON_TEST_CASE_ASSERTION_TYPE_TEST,
                                    active ? TEEIO_TEST_RESULT_PASS : TEEIO_TEST_RESULT_FAILED,
                                    "%s is %s after %s is torn down.", other->name,
                                    active ? "active" : "not active", stream->name);
    }
  }
}

// Tear down the streams which are left if setup or run did not complete
void multi_ide_test_multi_stream_2_teardown(void *test_context)
{
  multi_ide_teardown_all_streams(get_group_context(test_context));
}

// Set up all streams in the order of the streams list. KeyRefresh of a PCIE/CXL.io stream needs 1 more free key/iv slot group.
bool multi_ide_test_multi_stream_3_setup(void *test_context)
{
  multi_ide_test_group_context_t *group_context = get_group_context(test_context);

  if(!multi_ide_setup_all_streams(group_context)) {
    return false;
  }

  if(multi_ide_has_stream_type(group_context, false) &&
     pcie_ide_get_free_slot_group_num(&group_context->common.upper_port) < 1) {
    TEEIO_DEBUG((TEEIO_DEBUG_ERROR, "MultiStream.3 needs 1 free key/iv slot group in rootport KCBar after all streams are set up.\n"));
    multi_ide_teardown_all_streams(group_context);
    return false;
  }

  return true;
}

// Refresh the keys of all streams in list order for each round and check that all streams stay active
void multi_ide_test_multi_stream_3_run(void *test_context)
{
  ide_common_test_case_context_t *case_context = (ide_common_test_case_context_t *)test_context;
  multi_ide_test_group_context_t *group_context = get_group_context(test_context);
  int case_class = case_context->test_case->class_id;
  int case_id = case_context->test_case->case_id;
  bool passed[MAX_IDE_TEST_STREAM_NUM];
  bool all_passed = true;
  int rounds = 0;
  int cmd;

  check_streams_active(group_context, case_class, case_id, 1, "after setup");

  for(int i = 0; i < group_context->streams_cnt; i++) {
    passed[i] = true;
  }

  while(all_passed) {
    for(int i = 0; i < group_context->streams_cnt; i++) {
      multi_ide_dump_stream(group_context, &group_context->streams[i]);
    }

    if(g_test_rounds > 0 && g_test_interval > 0) {
      if(rounds >= g_test_rounds) {
        TEEIO_PRINT(("%d rounds of KeyRefresh are done.\n", g_test_rounds));
        break;
      }
      TEEIO_PRINT(("Wait %d seconds for next KeyRefresh of all streams. (Current Rounds %d).\n", g_test_interval, rounds));
      libspdm_sleep(1000 * 1000 * g_test_interval);
    } else {
      TEEIO_PRINT(("Run traffic. Press 'q' to quit test or any other keys to key_refresh all streams. (Current Rounds %d).\n", rounds));
      cmd = getchar();
      for(int c = cmd; c != '\n' && c != EOF; c = getchar());
      if(cmd == 'q' || cmd == 'Q' || cmd == EOF) {
        break;
      }
    }

    rounds++;
    for(int i = 0; i < group_context->streams_cnt; i++) {
      multi_ide_stream_t *stream = &group_context->streams[i];
      if(!multi_ide_refresh_stream(group_context, stream)) {
        TEEIO_DEBUG((TEEIO_DEBUG_ERROR, "KeyRefresh of %s failed in round %d.\n", stream->name, rounds));
        passed[i] = false;
        all_passed = false;
      }
    }

    // refreshing one stream shall not affect the other streams
    for(int i = 0; i < group_context->streams_cnt; i++) {
      multi_ide_stream_t *stream = &group_context->streams[i];
      if(!multi_ide_is_stream_active(group_context, stream)) {
        TEEIO_DEBUG((TEEIO_DEBUG_ERROR, "%s is not active after KeyRefresh round %d.\n", stream->name, rounds));
        passed[i] = false;
        all_passed = false;
      }
    }
  }

  for(int i = 0; i < group_context->streams_cnt; i++) {
    multi_ide_stream_t *stream = &group_context->streams[i];
    teeio_record_assertion_result(case_class, case_id, group_context->streams_cnt + 1 + i,
                                  IDE_COMMON_TEST_CASE_ASSERTION_TYPE_TEST,
                                  passed[i] ? TEEIO_TEST_RESULT_PASS : TEEIO_TEST_RESULT_FAILED,
                                  "%s KeyRefresh %s after %d rounds.", stream->name,
                                  passed[i] ? "succeeded and stream is active" : "failed or stream is not active", rounds);
  }
}

// Same as MultiStream.1: assertions 2N+1 ~ 3N check that the streams are torn down
void multi_ide_test_multi_stream_3_teardown(void *test_context)
{
  multi_ide_test_multi_stream_1_teardown(test_context);
}
