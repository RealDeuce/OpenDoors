#define UT_CUSTOM_MOCK_ODReserveRangeLock
static long free_slot;
static tODFileLock ticket;
static tODReserveLockResult returned;
static unsigned calls;
tODReserveLockResult utm_ODReserveRangeLock(int fd, long start, long length, BOOL write)
{
   UT_ASSERT_EQ_INT(7,fd);
   UT_ASSERT_EQ_INT(calls++,start);
   UT_ASSERT_EQ_INT(ticket.shared ? 1 : 256,length);
   UT_ASSERT_EQ_INT(!ticket.shared,write);
   return start == free_slot ? returned : kODReserveLockBusy;
}
static void test_ranges(void)
{
   ticket.file = 7;
   ticket.shared = FALSE;
   free_slot = 1;
   returned = kODReserveLockAcquired;
   calls = 0;
   UT_ASSERT_EQ_INT(OD_RESERVE_PENDING,utt_ODFileLockRange(&ticket));
   UT_ASSERT_EQ_INT(1,calls);
   free_slot = 0;
   calls = 0;
   UT_ASSERT_EQ_INT(OD_RESERVE_ACQUIRED,utt_ODFileLockRange(&ticket));
   ticket.shared = TRUE;
   free_slot = 3;
   calls = 0;
   UT_ASSERT_EQ_INT(OD_RESERVE_ACQUIRED,utt_ODFileLockRange(&ticket));
   UT_ASSERT_EQ_INT(3,ticket.slot);
   returned = kODReserveLockError;
   calls = 0;
   UT_ASSERT_EQ_INT(OD_RESERVE_ERROR,utt_ODFileLockRange(&ticket));
   free_slot = 256;
   calls = 0;
   UT_ASSERT_EQ_INT(OD_RESERVE_PENDING,utt_ODFileLockRange(&ticket));
   UT_ASSERT_EQ_INT(256,calls);
#if defined(ODPLAT_DOS) || defined(ODPLAT_DOS32)
   bODReserveDOSLocksUnavailable = TRUE;
   free_slot = calls = 0;
   returned = kODReserveLockAcquired;
   UT_ASSERT_EQ_INT(OD_RESERVE_ERROR,utt_ODFileLockRange(&ticket));
#endif
}
static const UTTestCase ut_cases[] = {{"shared slots and exclusion", test_ranges}};
