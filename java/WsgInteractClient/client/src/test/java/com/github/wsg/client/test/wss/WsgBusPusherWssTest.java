package com.github.wsg.client.test.wss;

import com.alibaba.fastjson2.JSON;
import com.github.wsg.client.OnMessageListener;
import com.github.wsg.client.WsgProtocolConstant;
import com.github.wsg.client.WsgInteractClient;
import com.github.wsg.client.inner.WebSocketConnClient;
import com.github.wsg.client.message.domain.TextMessage;
import com.github.wsg.client.test.config.ConnCreator;
import org.apache.commons.lang3.RandomStringUtils;
import org.java_websocket.client.WebSocketClient;
import org.java_websocket.handshake.ServerHandshake;

import java.net.URISyntaxException;
import java.util.HashMap;
import java.util.Map;
import java.util.concurrent.atomic.AtomicInteger;

/**
 * bus流量暂时不经过wsg绕,这样效率更高效。
 * 直接走wsgbus连接，由总线进行分发，wsg专注一点。这样更网络路由高效。
 * */
public class WsgBusPusherWssTest {

    static  boolean showLog = false;
    static volatile long clientHandlerMessageStart = System.currentTimeMillis();
    static volatile AtomicInteger clientReceiveMessageCount = new AtomicInteger();

    static Map<String,Object> connectInfo = new HashMap<>();

    public static void main(String[] args) throws URISyntaxException, InterruptedException {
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
        WebSocketClient client = new WebSocketConnClient(ConnCreator.getClientWssConnConfig()) {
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
        client.send(ConnCreator.CMD_QUERY_CONNINFO);
        Thread.sleep(3000);
        long start = System.currentTimeMillis();
        String message = RandomStringUtils.randomAlphanumeric(1024);
        String clientWsgId = (String) connectInfo.get(WsgProtocolConstant.WSGID);
        String clientConnId = (String) connectInfo.get(WsgProtocolConstant.CONNID);

        TextMessage text = new TextMessage();
        text.setWsgId(clientWsgId);
        text.setPort("9001");
        text.setConnId(clientConnId);
        text.setMsg("#start_");
        for(int i=0; i < 10000*200; i++)  {
            text.setMsg(message);
            wsgInteractClient.sendTextMessage(text);
        }
        text.setMsg("#end_");
        wsgInteractClient.sendTextMessage(text);
        System.out.println("server send message end " + (System.currentTimeMillis() - start));
    }
}
