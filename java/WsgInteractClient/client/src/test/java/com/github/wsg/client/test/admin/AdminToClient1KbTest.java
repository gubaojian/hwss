package com.github.wsg.client.test.admin;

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
import java.nio.ByteBuffer;
import java.nio.charset.StandardCharsets;
import java.util.HashMap;
import java.util.Map;
import java.util.concurrent.atomic.AtomicInteger;

/**
 * server->client
 * packExecutor默认单线程10万。
 * 如果需要提高QPS,增加pack线程池数量，提示序列化性能，
 * 用connId和Executor绑定，保证有序性。进行绑定提升效率到18-20万。
 * */
public class AdminToClient1KbTest {
    static  boolean showLog = false;
    static volatile long clientHandlerMessageStart = System.currentTimeMillis();
    static volatile AtomicInteger clientReceiveMessageCount = new AtomicInteger();

    static Map<String,Object> connectInfo = new HashMap<>();

    public static void main(String[] args) throws URISyntaxException, InterruptedException {
        ConnConfig connConfig = ConnCreator.getAdminWsConnConfig();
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
        wsgInteractClient.connect();
        URI clientUri = new URI("ws://127.0.0.1:9001/client?role=client&appId=434608808308&appSecret=mtnXNik41BYaUSNgLDxWmxoDCmUyl9El&jwtToken=eyJhbGciOiJIUzI1NiJ9.eyJjb25uSWQiOiI3ZDIyOTZjZi1hMzFlLTQ5YjctYWQwZi1hOGRhODlhOWI4NjkiLCJpYXQiOjE3NDc4ODEwODl9.bY72ZsXHB4KjnsJTFyyXV0ygZznmAuf4H51MSYGqjZU");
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
        Thread.sleep(1000);
        client.send("cmdQueryConnInfo");
        Thread.sleep(3000);
        long start = System.currentTimeMillis();
        String message = RandomStringUtils.randomAlphanumeric(1024);
        String connectWsgId = (String) connectInfo.get(WsgProtocolConstant.WSGID);
        String connectConnId = (String) connectInfo.get(WsgProtocolConstant.CONNID);
        System.out.println("wsgId " + connConfig.getTargetId() + " connId " + connectConnId);
        TextMessage text = new TextMessage();
        text.setWsgId(connectWsgId);
        text.setPort("9001");
        text.setConnId(connectConnId);
        text.setMsg("#start_");
        wsgInteractClient.sendTextMessage(text);
        byte[] bts = message.getBytes(StandardCharsets.UTF_8);
        for(int i=0; i < 10000*200; i++) {
            text.setMsg(message);
            wsgInteractClient.sendTextMessage(text);
        }
        text.setMsg("#end_");
        wsgInteractClient.sendTextMessage(text);
        System.out.println("server send message end " + (System.currentTimeMillis() - start));
    }
}
