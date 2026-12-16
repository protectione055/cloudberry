#include <stdarg.h>
#include <stddef.h>
#include <setjmp.h>
#include "cmockery.h"

#include "postgres.h"
#include "utils/memutils.h"
#include "utils/resowner.h"
#include "utils/faultinjector.h"
#include "utils/snapshot.h"
#include "storage/fd.h"

#include "../sharedsnapshot.c"

static void
test_boundaries_of_CreateSharedSnapshotArray(void **state)
{
	Size		size;
	char	   *allocation;
	SharedSnapshotStruct *array;
	SharedSnapshotSlot *slots;
	LWLockPadded *locks;

	MaxBackends = 2;
	size = SharedSnapshotShmemSize();
	allocation = malloc(size + PG_CACHE_LINE_SIZE);
	array = (SharedSnapshotStruct *) CACHELINEALIGN(allocation);
	slots = (SharedSnapshotSlot *) (array + 1);
	locks = (LWLockPadded *) CACHELINEALIGN(slots + NUM_SHARED_SNAPSHOT_SLOTS);

	assert_true((char *) (locks + NUM_SHARED_SNAPSHOT_SLOTS) == (char *) array + size);

	for (int i = 0; i < NUM_SHARED_SNAPSHOT_SLOTS; i++)
	{
		expect_value(LWLockInitialize, lock, &locks[i].lock);
		expect_value(LWLockInitialize, tranche_id, LWTRANCHE_SHARED_SNAPSHOT);
		will_be_called(LWLockInitialize);
	}

	/* Attaching to the same allocation must leave live locks alone. */
	for (int found = 0; found <= 1; found++)
	{
		expect_string(ShmemInitStruct, name, "Shared Snapshot");
		expect_value(ShmemInitStruct, size, size);
		expect_any(ShmemInitStruct, foundPtr);
		will_return(ShmemInitStruct, array);
		will_assign_value(ShmemInitStruct, foundPtr, (bool) found);

		CreateSharedSnapshotArray();

		assert_true(array->maxSlots == NUM_SHARED_SNAPSHOT_SLOTS);
		assert_true(array->slots == slots);
		for (int i = 0; i < array->maxSlots; i++)
			assert_true(array->slots[i].slotLock == &locks[i].lock);
	}

	free(allocation);
}

int
main(int argc, char* argv[])
{
	cmockery_parse_arguments(argc, argv);

	const UnitTest tests[] = {
		unit_test(test_boundaries_of_CreateSharedSnapshotArray)
	};
	MemoryContextInit();
	InitFileAccess();
	return run_tests(tests);
}
