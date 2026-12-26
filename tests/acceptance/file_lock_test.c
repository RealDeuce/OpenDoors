#define OD_ACCEPTANCE_NO_LOCAL_CONFIG
#include "test_support.h"

int main(void)
{
   const char *path = "ODLOCK.LCK";
   tODFileLock *first, *second, *writer;
   OD_TEST_CHECK(od_lock_file(path, TRUE, 0, &first) == OD_RESERVE_ACQUIRED);
   OD_TEST_CHECK(od_lock_file(path, TRUE, 0, &second) == OD_RESERVE_ACQUIRED);
   OD_TEST_CHECK(od_unlock_file(first));
   OD_TEST_CHECK(od_lock_file(path, FALSE, 15, &writer) == OD_RESERVE_PENDING);
   OD_TEST_CHECK(writer == NULL);
   OD_TEST_CHECK(od_unlock_file(second));
   OD_TEST_CHECK(od_lock_file(path, FALSE, 0, &writer) == OD_RESERVE_ACQUIRED);
   OD_TEST_CHECK(od_lock_file(path, TRUE, 0, &first) == OD_RESERVE_PENDING);
   OD_TEST_CHECK(od_unlock_file(writer));
   OD_TEST_CHECK(od_get_exit_info() == NULL);
   OD_TEST_CHECK(remove(path) == 0);
   return 0;
}
