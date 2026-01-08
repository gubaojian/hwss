package com.github.wsg.client.test.bus;

import com.alibaba.fastjson2.JSON;
import com.github.wsg.client.test.config.ConnCreator;
import org.apache.commons.lang3.RandomStringUtils;
import com.github.wsg.client.OnMessageListener;
import com.github.wsg.client.WsgProtocolConstant;
import com.github.wsg.client.WsgInteractClient;
import org.java_websocket.client.WebSocketClient;
import org.java_websocket.handshake.ServerHandshake;

import java.net.URI;
import java.net.URISyntaxException;
import java.util.HashMap;
import java.util.Map;
import java.util.concurrent.atomic.AtomicInteger;

/**
 * bus流量暂时不经过wsg绕,这样效率更高效。
 * 直接走wsgbus连接，由总线进行分发，wsg专注一点。这样更网络路由高效。
 * */
public class BusPusherTestMultiAdmin {

    static  boolean showLog = false;
    static volatile long clientHandlerMessageStart = System.currentTimeMillis();
    static volatile AtomicInteger clientReceiveMessageCount = new AtomicInteger();

    static Map<String,Object> connectInfo = new HashMap<>();

    public static void main(String[] args) throws URISyntaxException, InterruptedException {
        String busId = "wsgBusId_685208380980";
        URI busPusherUri = new URI("ws://127.0.0.1:6001/wsgbus?role=pusher&pusherAppId=181713074824&pusherAppToken=Y8FG0tbs7pgujQccNcEABIuW1it2Rhfg");

        WsgInteractClient wsgInteractClient = new WsgInteractClient();
        //wsgService.addWsgAdmin(wsgId, serverUri);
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
        URI clientUri = new URI("ws://127.0.0.1:9001/wsg?role=client&appId=434608808308&appToken=mtnXNik41BYaUSNgLDxWmxoDCmUyl9El");
        WebSocketClient client = new WebSocketClient(clientUri) {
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
        String wsgId2 = (String) connectInfo.get(WsgProtocolConstant.WSGID);
        String connId = (String) connectInfo.get(WsgProtocolConstant.CONNID);
        /**
        System.out.println("wsgId " + wsgId2 + " connId " + connId);
        wsgInteractClient.sendTextMessage(wsgId2, connId, "#start_");
        for(int i=0; i < 10000*200; i++) {
            wsgInteractClient.sendTextMessage(wsgId2, connId, message);
            wsgInteractClient2.sendTextMessage(wsgId2, connId, message);
        }
        wsgInteractClient.sendTextMessage(wsgId2, connId, "#end_");
        System.gc();
        System.gc();
        System.out.println("server send message end " + (System.currentTimeMillis() - start));*/
    }
}
