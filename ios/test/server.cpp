// The PC's side for the test: PhoneTransfer without the game around it.
#include "../../Core/GeneralsX/UI/Source/PhoneTransfer.h"

#include <cstdio>
#include <unistd.h>

int main(int, char **argv)
{
	PhoneTransfer transfer;
	if (!transfer.start({ argv[1], argv[2] }))
	{
		puts(transfer.error().c_str());
		return 1;
	}
	puts(transfer.address().c_str());
	fflush(stdout);
	while (transfer.state() != PhoneTransfer::STATE_DONE)
		usleep(100 * 1000);
	puts("done");
	fflush(stdout);
	sleep(5);
}
