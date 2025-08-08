package com.github.wsg.client.test.http;

import okhttp3.*;
import org.apache.commons.lang3.RandomStringUtils;
import org.jetbrains.annotations.NotNull;

import java.io.IOException;
import java.util.Arrays;
import java.util.concurrent.Executor;
import java.util.concurrent.Executors;
import java.util.concurrent.ScheduledExecutorService;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.atomic.AtomicInteger;

public class HttpWsgBusPusherTest2 {

    private static final MediaType JSON = MediaType.get("application/json; charset=utf-8");

    public static void main(String[] args) throws InterruptedException {
        Executor submit = Executors.newFixedThreadPool(4);
        ScheduledExecutorService scheduledExecutorService = Executors.newScheduledThreadPool(128);
        OkHttpClient.Builder builder = new OkHttpClient.Builder();
        builder.connectionPool(new ConnectionPool(512, 5, TimeUnit.MINUTES));
        Dispatcher dispatcher = new Dispatcher(scheduledExecutorService);
        dispatcher.setMaxRequests(2048);
        dispatcher.setMaxRequestsPerHost(512);
        builder.dispatcher(dispatcher);
        builder.protocols(Arrays.asList(Protocol.HTTP_2, Protocol.HTTP_1_1));

        OkHttpClient client = builder.build();
        String url  = "http://127.0.0.1:6001/sendMsg?role=pusher&pusherAppId=181713074824&pusherAppToken=Y8FG0tbs7pgujQccNcEABIuW1it2Rhfg";
        String json = RandomStringUtils.randomAlphanumeric(256);
        final AtomicInteger count = new AtomicInteger(0);
        int times = 100000;
        long start = System.currentTimeMillis();

        RequestBody body = RequestBody.create(json, JSON);
        Request request = new Request.Builder()
                .url(url)
                .post(body)
                .build();
        client.newCall(request).enqueue(new Callback() {
            @Override
            public void onFailure(@NotNull Call call, @NotNull IOException e) {
                System.out.println("ioe" + e.getMessage());
                count.incrementAndGet();
            }

            @Override
            public void onResponse(@NotNull Call call, @NotNull Response response) throws IOException {
                count.incrementAndGet();
                response.close();
            }
        });

        System.out.println(Thread.currentThread().getName());
        for(int i=0; i<200; i++){
            submit.execute(new Runnable() {
                @Override
                public void run() {
                    for (int i=0; i<500; i++) {
                        RequestBody body = RequestBody.create(json, JSON);
                        Request request = new Request.Builder()
                                .url(url)
                                .post(body)
                                .build();
                        client.newCall(request).enqueue(new Callback() {
                            @Override
                            public void onFailure(@NotNull Call call, @NotNull IOException e) {
                                System.out.println("ioe" + e.getMessage());
                                count.incrementAndGet();
                            }

                            @Override
                            public void onResponse(@NotNull Call call, @NotNull Response response) throws IOException {
                                count.incrementAndGet();
                                response.close();
                            }
                        });
                    }
                }
            });
        }
        System.out.println(" equeue time " + (System.currentTimeMillis() - start));
        while (count.get() < times) {
            Thread.sleep(500);
            System.out.println(count.get() + " time " + (System.currentTimeMillis() - start));
        }
    }
}
