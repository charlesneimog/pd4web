#include "pd4web_compiler.hpp"

#import <Foundation/Foundation.h>
#include <dispatch/dispatch.h>

#include <stdexcept>

std::pair<int, std::string> Pd4Web::fetchLatestRelease(const char *host, const char *path,
                                                       const httplib::Headers &headers) {
    @autoreleasepool {
        constexpr int timeoutSeconds = 10;
        NSString *url = [NSString stringWithFormat:@"https://%s%s", host, path];
        NSMutableURLRequest *request =
            [NSMutableURLRequest requestWithURL:[NSURL URLWithString:url]];
        for (const auto &[name, value] : headers) {
            [request setValue:[NSString stringWithUTF8String:value.c_str()]
                forHTTPHeaderField:[NSString stringWithUTF8String:name.c_str()]];
        }

        NSURLSessionConfiguration *config = [NSURLSessionConfiguration ephemeralSessionConfiguration];
        config.timeoutIntervalForRequest = timeoutSeconds;
        config.timeoutIntervalForResource = timeoutSeconds;
        NSURLSession *session = [NSURLSession sessionWithConfiguration:config];
        dispatch_semaphore_t complete = dispatch_semaphore_create(0);
        __block NSData *body = nil;
        __block NSURLResponse *response = nil;
        __block NSError *requestError = nil;
        NSURLSessionDataTask *task = [session dataTaskWithRequest:request
            completionHandler:^(NSData *data, NSURLResponse *urlResponse, NSError *error) {
                body = data;
                response = urlResponse;
                requestError = error;
                dispatch_semaphore_signal(complete);
            }];
        [task resume];

        const auto deadline = dispatch_time(DISPATCH_TIME_NOW, timeoutSeconds * NSEC_PER_SEC);
        if (dispatch_semaphore_wait(complete, deadline) != 0) {
            [session invalidateAndCancel];
            throw std::runtime_error("GitHub request timed out");
        }
        [session finishTasksAndInvalidate];

        if (requestError) {
            throw std::runtime_error(requestError.localizedDescription.UTF8String);
        }
        if (![response isKindOfClass:[NSHTTPURLResponse class]]) {
            throw std::runtime_error("GitHub returned no HTTP response");
        }

        const auto status = static_cast<int>(((NSHTTPURLResponse *)response).statusCode);
        const auto size = body.length;
        return {status, size ? std::string(static_cast<const char *>(body.bytes), size) : ""};
    }
}
