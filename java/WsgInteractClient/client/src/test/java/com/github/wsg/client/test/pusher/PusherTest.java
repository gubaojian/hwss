package com.github.wsg.client.test.pusher;

import com.alibaba.fastjson2.JSON;
import com.github.wsg.client.ConnConfig;
import com.github.wsg.client.WsgProtocolConstant;
import com.github.wsg.client.message.domain.TextMessage;
import com.github.wsg.client.test.config.ConnCreator;
import org.apache.commons.lang3.RandomStringUtils;
import org.java_websocket.client.WebSocketClient;
import org.java_websocket.handshake.ServerHandshake;
import com.github.wsg.client.OnMessageListener;
import com.github.wsg.client.WsgInteractClient;

import java.net.URI;
import java.net.URISyntaxException;
import java.util.HashMap;
import java.util.Map;
import java.util.concurrent.atomic.AtomicInteger;

public class PusherTest {

    static  boolean showLog = false;
    static volatile long clientHandlerMessageStart = System.currentTimeMillis();
    static volatile AtomicInteger clientReceiveMessageCount = new AtomicInteger();

    static Map<String,Object> connectInfo = new HashMap<>();

    public static void main(String[] args) throws URISyntaxException, InterruptedException {
        URI serverUri = new URI("wss://127.0.0.1:8001/wsg?role=admin&adminAppId=081713074824&adminAppToken=Y8FG0tbs7pgujQccNcEABIuW1it2Rhfw");
        String wsgId = "wss_685208380980";
        ConnConfig connConfig = new ConnConfig(wsgId, serverUri, "127.0.0.1");

        WsgInteractClient wsgInteractClient = new WsgInteractClient();
        wsgInteractClient.addWsgAdmin(connConfig);
        wsgInteractClient.setMessageListener(new OnMessageListener() {
            @Override
            public void onTextMessage(String message, Map<String, Object> source) {

            }

            @Override
            public void onBinaryMessage(byte[] message, Map<String, Object> source) {

            }
        });
        //连接到对应的pusher网关
        wsgInteractClient.addWsgPusher(ConnCreator.getPusherWssConnConfig());
        wsgInteractClient.connect();
        URI clientUri = new URI("wss://127.0.0.1:8002/wsg?role=client&appId=434608808308&appToken=mtnXNik41BYaUSNgLDxWmxoDCmUyl9El");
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
                System.out.println("client be closed " + i  + " " + s + b);
            }

            @Override
            public void onError(Exception e) {
                System.out.println("client be onError " +  e);
            }
        };
        client.connectBlocking();
        client.send("connInfo");
        Thread.sleep(3000);
        long start = System.currentTimeMillis();
        String wsgId2 = (String) connectInfo.get(WsgProtocolConstant.WSGID);
        String connId = (String) connectInfo.get(WsgProtocolConstant.CONNID);
        String message = RandomStringUtils.randomAlphanumeric(1024);
        System.out.println("wsgId " + wsgId2 + " connId " + connId);
        TextMessage text = new TextMessage();
        text.setWsgId(wsgId2);
        text.setPort("9001");
        text.setConnId(connId);
        text.setMsg("#start_");
        wsgInteractClient.sendTextMessage(text);
        for(int i=0; i < 10000*200; i++) {
            text.setMsg(message);
            wsgInteractClient.sendTextMessage(text);
        }
        text.setMsg("#end_");
        wsgInteractClient.sendTextMessage(text);
        System.out.println("server send message end " + (System.currentTimeMillis() - start));
    }

}
