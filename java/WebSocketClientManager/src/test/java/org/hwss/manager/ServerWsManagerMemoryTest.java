package org.hwss.manager;

import org.apache.commons.lang3.RandomStringUtils;
import org.hwss.manager.inner.FastUtf8TextFrame;
import org.java_websocket.client.WebSocketClient;
import org.java_websocket.handshake.ServerHandshake;

import java.net.URI;
import java.net.URISyntaxException;
import java.util.Map;
import java.util.concurrent.atomic.AtomicInteger;

/**
 * client->server->client
 * */
public class ServerWsManagerMemoryTest {

    static  boolean showLog = false;
    static volatile long serverHandlerMessageStart = System.currentTimeMillis();
    static volatile AtomicInteger serverReceiveMessageCount = new AtomicInteger();
    static volatile long clientReceiveMessageStart = System.currentTimeMillis();
    static volatile AtomicInteger clientReceiveMessageCount = new AtomicInteger();

    public static void main(String[] args) throws URISyntaxException, InterruptedException {
        URI serverUri = new URI("ws://127.0.0.1:9001/wsg?role=server&serverAppId=081713074824&serverAppToken=Y8FG0tbs7pgujQccNcEABIuW1it2Rhfw");
        ServerWsManager serverWsManager = new ServerWsManager(serverUri);
        serverWsManager.setMessageListener(new MessageListener() {
            @Override
            public void onTextMessage(String message, Map<String, Object> source) {
                if (message.startsWith("#start_")) {
                    serverHandlerMessageStart = System.currentTimeMillis();
                }
                serverReceiveMessageCount.incrementAndGet();
                if (message.startsWith("#end_")) {
                    System.out.println("server receive message end " +
                            (System.currentTimeMillis() - serverHandlerMessageStart)
                            + " receive message " + serverReceiveMessageCount.get()
                    );
                }
                serverWsManager.sendTextMessage(
                        (String) source.get(ProtocolKeys.HWSSID),
                        (String) source.get(ProtocolKeys.CONNID),
                        message
               );
            }

            @Override
            public void onBinaryMessage(byte[] message, Map<String, Object> source) {

            }
        });
        serverWsManager.connect();
        URI clientUri = new URI("ws://127.0.0.1:9001/wsg?role=client&appId=434608808308&appToken=mtnXNik41BYaUSNgLDxWmxoDCmUyl9El");
        WebSocketClient client = new WebSocketClient(clientUri) {
            @Override
            public void onOpen(ServerHandshake serverHandshake) {

            }

            @Override
            public void onMessage(String s) {
                clientReceiveMessageCount.incrementAndGet();
                if (clientReceiveMessageCount.get() % 10000 == 0) {
                    System.out.println("client receive messageCount  " + clientReceiveMessageCount
                    + " " + (System.currentTimeMillis() - serverHandlerMessageStart));
                }
                if (s.startsWith("#end_") ||  showLog) {
                    System.out.println("client receive message end  "
                            + (System.currentTimeMillis()-serverHandlerMessageStart)
                            + " message count "
                            + serverReceiveMessageCount);
                    showLog = true;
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
        Thread.sleep(300);
        long start = System.currentTimeMillis();
        String message = RandomStringUtils.randomAlphanumeric(1024);

         for(int m=0; m<1000; m++) {

             client.send("#start_");
             for (int i = 0; i < 10000 * 200; i++) {
                 FastUtf8TextFrame fastUtf8TextFrame = FastUtf8TextFrame.createUtf8TextFrame(message);
                 client.sendFrame(fastUtf8TextFrame);
             }

             client.send("#end_");
             Thread.sleep(60*1000);
             System.gc();
         }
        System.out.println("client send message end " + (System.currentTimeMillis() - start));
    }
}
