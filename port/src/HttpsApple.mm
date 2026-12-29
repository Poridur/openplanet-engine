/* OpenPlanet Engine - HTTPS download, macOS and iOS (NSURLSession)
 * Copyright (c) 2026 OpenPlanet Engine contributors. ISC License, see LICENSE.
 * See port/include/PlatformHttps.h. Compiled with -fobjc-arc. */
#include <PlatformHttps.h>
#import <Foundation/Foundation.h>

bool PortHttpsGet(const std::string &sUrl, const std::string &sOutFile, uint64_t nMax,
                  std::string &rError, const PortDownloadProgress &fnProgress)
	{
	@autoreleasepool
		{
		NSURL *pUrl = [NSURL URLWithString:[NSString stringWithUTF8String:sUrl.c_str()]];
		NSURL *pOut = [NSURL fileURLWithPath:[NSString stringWithUTF8String:sOutFile.c_str()]];
		if (!pUrl || !pOut) { rError = "invalid address: " + sUrl; return false; }
		NSURLSessionConfiguration *pCfg = [NSURLSessionConfiguration ephemeralSessionConfiguration];
		pCfg.timeoutIntervalForRequest = 30;
		NSURLSession *pSession = [NSURLSession sessionWithConfiguration:pCfg];
		dispatch_semaphore_t sem = dispatch_semaphore_create(0);
		__block std::string sErr;
		NSURLSessionDownloadTask *pTask = [pSession downloadTaskWithURL:pUrl
			completionHandler:^(NSURL *pLocation, NSURLResponse *pResponse, NSError *pError)
			{
			NSInteger iStatus = [pResponse isKindOfClass:[NSHTTPURLResponse class]] ? ((NSHTTPURLResponse *) pResponse).statusCode : 0;
			if (pError) sErr = pError.code == NSURLErrorCancelled ? "cancelled" : std::string(pError.localizedDescription.UTF8String ?: "network error");
			else if (iStatus != 200) sErr = "server answered HTTP " + std::to_string((long) iStatus);
			else if (!pLocation) sErr = "no data";
			else
				{
				/* the temporary file is gone after this block */
				NSFileManager *pFm = [NSFileManager defaultManager];
				[pFm removeItemAtURL:pOut error:nil];
				NSError *pMoveErr = nil;
				if (![pFm moveItemAtURL:pLocation toURL:pOut error:&pMoveErr])
					sErr = std::string("could not write ") + sOutFile + ": " + (pMoveErr.localizedDescription.UTF8String ?: "");
				}
			dispatch_semaphore_signal(sem);
			}];
		[pTask resume];
		bool fCancelled = false, fTooLarge = false;
		while (dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 200 * NSEC_PER_MSEC)))
			{
			if (fCancelled) continue;
			uint64_t nDone = (uint64_t) MAX(pTask.countOfBytesReceived, 0);
			int64_t nExpected = pTask.countOfBytesExpectedToReceive;
			if (nDone > nMax || (nExpected > 0 && (uint64_t) nExpected > nMax))
				{ fTooLarge = true; [pTask cancel]; fCancelled = true; continue; }
			if (fnProgress && !fnProgress(nDone, nMax)) { [pTask cancel]; fCancelled = true; }
			}
		[pSession finishTasksAndInvalidate];
		if (fTooLarge) sErr = "the file is larger than expected";
		else if (fCancelled && sErr.empty()) sErr = "cancelled";
		rError = sErr;
		return sErr.empty();
		}
	}
