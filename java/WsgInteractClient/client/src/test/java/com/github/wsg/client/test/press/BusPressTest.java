package com.github.wsg.client.test.press;

import com.alibaba.fastjson2.JSON;
import com.github.wsg.client.inner.WebSocketConnClient;
import com.github.wsg.client.test.config.ConnCreator;
import org.apache.commons.lang3.RandomStringUtils;
import org.java_websocket.client.WebSocketClient;
import org.java_websocket.handshake.ServerHandshake;
import com.github.wsg.client.OnMessageListener;
import com.github.wsg.client.ProtocolConstant;
import com.github.wsg.client.WsgInteractClient;

import java.net.URI;
import java.net.URISyntaxException;
import java.nio.ByteBuffer;
import java.nio.charset.StandardCharsets;
import java.util.HashMap;
import java.util.Map;
import java.util.concurrent.atomic.AtomicInteger;

/**
 * 15万左右
 * */
public class BusPressTest {
    static  boolean showLog = false;
    static volatile long clientHandlerMessageStart = System.currentTimeMillis();
    static volatile AtomicInteger clientReceiveMessageCount = new AtomicInteger();

    static Map<String,Object> connectInfo = new HashMap<>();

    public static void main(String[] args) throws URISyntaxException, InterruptedException {
        String busId = "wsgBusId_685208380980";
        URI busPusherUri = new URI("ws://127.0.0.1:6001/wsgbus?role=pusher&pusherAppId=181713074824&pusherAppToken=Y8FG0tbs7pgujQccNcEABIuW1it2Rhfg");

        WsgInteractClient wsgInteractClient = new WsgInteractClient();
        wsgInteractClient.addWsgBusPusher(ConnCreator.getBusPusherWsConnConfig());
        wsgInteractClient.setMessageListener(new OnMessageListener() {
            @Override
            public void onTextMessage(String message, Map<String, Object> source) {

            }

            @Override
            public void onBinaryMessage(byte[] message, Map<String, Object> source) {

            }
        });
        wsgInteractClient.connect();
        Thread.sleep(2000);
        String wsgId3 = "ws_685208380980";
        WsgInteractClient wsgInteractClient2 = new WsgInteractClient();
        //wsgService2.addWsgAdmin(wsgId3, serverUri);
        wsgInteractClient2.addWsgBusPusher(ConnCreator.getBusPusherWsConnConfig());
        wsgInteractClient2.connect();
        Thread.sleep(2000);
        WebSocketClient client = new WebSocketConnClient(ConnCreator.getClientWsConnConfig()) {
            @Override
            public void onOpen(ServerHandshake serverHandshake) {

            }

            @Override
            public void onMessage(String message) {
                if (message.startsWith("{") || message.endsWith("}")) {
                    connectInfo = JSON.parseObject(message);
                }
                if (message.startsWith("#start_")) {
                    clientHandlerMessageStart = System.currentTimeMillis();
                }
                if (clientReceiveMessageCount.get() % 10000 == 0) {
                    System.out.println("client receive messageCount  " + clientReceiveMessageCount
                            + " " + (System.currentTimeMillis() - clientHandlerMessageStart));
                }
                clientReceiveMessageCount.incrementAndGet();
                if (message.startsWith("#end_")) {
                    System.out.println("client receive message end " +
                            (System.currentTimeMillis() - clientHandlerMessageStart)
                            + " receive message " + clientReceiveMessageCount.get()
                    );
                }
            }

            @Override
            public void onMessage(ByteBuffer bytes) {
                if (clientReceiveMessageCount.get() % 10000 == 0) {
                    System.out.println("client receive messageCount  " + clientReceiveMessageCount
                            + " " + (System.currentTimeMillis() - clientHandlerMessageStart));
                }
                clientReceiveMessageCount.incrementAndGet();
            }

            @Override
            public void onClose(int i, String s, boolean b) {

            }

            @Override
            public void onError(Exception e) {

            }
        };
        client.connectBlocking();
        client.send("connInfo");
        Thread.sleep(3000);
        long start = System.currentTimeMillis();
        String message = RandomStringUtils.randomAlphanumeric(1024);
        String wsgId2 = (String) connectInfo.get(ProtocolConstant.WSGID);
        String connId = (String) connectInfo.get(ProtocolConstant.CONNID);
        System.out.println("wsgId " + wsgId2 + " connId " + connId);
        byte[] bts = message.getBytes(StandardCharsets.UTF_8);
        Thread sendThread = new Thread(new Runnable() {
            @Override
            public void run() {
                for(int i=0; i < 10000*200; i++) {
                    wsgInteractClient2.sendBinaryMessage(wsgId2, connId, bts);
                }
            }
        });
        sendThread.start();
        wsgInteractClient.sendTextMessage(wsgId2, connId, "#start_");

        for(int i=0; i < 10000*200; i++) {
            wsgInteractClient.sendBinaryMessage(wsgId2, connId,  bts);
        }
        sendThread.join();
        wsgInteractClient.sendTextMessage(wsgId2, connId, "#end_");
        System.gc();
        System.gc();
        System.out.println("server send message end " + (System.currentTimeMillis() - start));
    }
}
