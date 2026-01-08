package com.github.wsg.client.test.press;

import com.github.wsg.client.message.domain.TextMessage;
import org.apache.commons.lang3.RandomStringUtils;
import org.java_websocket.WebSocketImpl;
import org.java_websocket.client.WebSocketClient;
import org.java_websocket.framing.BinaryFrame;
import org.java_websocket.handshake.ServerHandshake;
import com.github.wsg.client.inner.protocol.PackerProtocol;

import java.net.URI;
import java.net.URISyntaxException;
import java.nio.ByteBuffer;
import java.util.*;
import java.util.concurrent.atomic.AtomicInteger;

public class BusPressTest4 {
    static  boolean showLog = false;
    static volatile long clientHandlerMessageStart = System.currentTimeMillis();
    static volatile AtomicInteger clientReceiveMessageCount = new AtomicInteger();

    static Map<String,Object> connectInfo = new HashMap<>();

    public static void main(String[] args) throws URISyntaxException, InterruptedException {
        String busId = "wsgBusId_685208380980";
        URI busPusherUri = new URI("ws://127.0.0.1:6001/wsgbus?role=pusher&pusherAppId=181713074824&pusherAppToken=Y8FG0tbs7pgujQccNcEABIuW1it2Rhfg");
        WebSocketClient wsgInteractClient = new WebSocketClient(busPusherUri) {
            @Override
            public void onOpen(ServerHandshake serverHandshake) {

            }

            @Override
            public void onMessage(String message) {

            }

            @Override
            public void onClose(int i, String s, boolean b) {

            }

            @Override
            public void onError(Exception e) {

            }
        };
        wsgInteractClient.connect();
        Thread.sleep(2000);
        WebSocketClient wsgInteractClient2 = new WebSocketClient(busPusherUri) {
            @Override
            public void onOpen(ServerHandshake serverHandshake) {

            }

            @Override
            public void onMessage(String message) {

            }

            @Override
            public void onClose(int i, String s, boolean b) {

            }

            @Override
            public void onError(Exception e) {

            }
        };
        wsgInteractClient2.connect();

        WebSocketClient wsgInteractClient3 = new WebSocketClient(busPusherUri) {
            @Override
            public void onOpen(ServerHandshake serverHandshake) {

            }

            @Override
            public void onMessage(String message) {

            }

            @Override
            public void onClose(int i, String s, boolean b) {

            }

            @Override
            public void onError(Exception e) {

            }
        };
        wsgInteractClient3.connect();
        WebSocketClient wsgInteractClient4 = new WebSocketClient(busPusherUri) {
            @Override
            public void onOpen(ServerHandshake serverHandshake) {

            }

            @Override
            public void onMessage(String message) {

            }

            @Override
            public void onClose(int i, String s, boolean b) {

            }

            @Override
            public void onError(Exception e) {

            }
        };
        wsgInteractClient4.connect();
        WebSocketClient wsgInteractClient5 = new WebSocketClient(busPusherUri) {
            @Override
            public void onOpen(ServerHandshake serverHandshake) {

            }

            @Override
            public void onMessage(String message) {

            }

            @Override
            public void onClose(int i, String s, boolean b) {

            }

            @Override
            public void onError(Exception e) {

            }
        };
        wsgInteractClient5.connect();
        WebSocketClient wsgInteractClient6 = new WebSocketClient(busPusherUri) {
            @Override
            public void onOpen(ServerHandshake serverHandshake) {

            }

            @Override
            public void onMessage(String message) {

            }

            @Override
            public void onClose(int i, String s, boolean b) {

            }

            @Override
            public void onError(Exception e) {

            }
        };
        wsgInteractClient6.connect();
        Thread.sleep(2000);
        long start = System.currentTimeMillis();
        System.out.println("server send message start " + System.currentTimeMillis());
        String message = RandomStringUtils.randomAlphanumeric(1024);
        String wsgId2 =  "ws_685208380980";
        String connId = UUID.randomUUID().toString();
        System.out.println("wsgId " + wsgId2 + " connId " + connId);
        PackerProtocol protocol = new PackerProtocol();
        byte[] bts = protocol.packText(TextMessage.createText(wsgId2, "9001", connId, message)).toNoneShareBuffer();
        Thread sendThread = new Thread(new Runnable() {
            @Override
            public void run() {
                //去掉mask对性能影响，直接写编码好的数据
                BinaryFrame binaryFrame = new BinaryFrame();
                binaryFrame.setPayload(ByteBuffer.wrap(bts));
                WebSocketImpl impl = (WebSocketImpl) wsgInteractClient2.getConnection();
                List<ByteBuffer> buffers = new ArrayList<>();
                buffers.add(impl.createEncodedBinaryFrame(binaryFrame));
                for(int i=0; i < 10000*200; i++) {
                    impl.sendEncodedBinaryFrames(buffers);
                }
            }
        });
        sendThread.start();
        Thread sendThread3 = new Thread(new Runnable() {
            @Override
            public void run() {
                BinaryFrame binaryFrame = new BinaryFrame();
                binaryFrame.setPayload(ByteBuffer.wrap(bts));
                WebSocketImpl impl = (WebSocketImpl) wsgInteractClient3.getConnection();
                List<ByteBuffer> buffers = new ArrayList<>();
                buffers.add(impl.createEncodedBinaryFrame(binaryFrame));
                for(int i=0; i < 10000*200; i++) {
                    impl.sendEncodedBinaryFrames(buffers);
                }
            }
        });
        sendThread3.start();
        Thread sendThread4 = new Thread(new Runnable() {
            @Override
            public void run() {
                BinaryFrame binaryFrame = new BinaryFrame();
                binaryFrame.setPayload(ByteBuffer.wrap(bts));
                WebSocketImpl impl = (WebSocketImpl) wsgInteractClient4.getConnection();
                List<ByteBuffer> buffers = new ArrayList<>();
                buffers.add(impl.createEncodedBinaryFrame(binaryFrame));
                for(int i=0; i < 10000*200; i++) {
                    impl.sendEncodedBinaryFrames(buffers);
                }
            }
        });
        sendThread4.start();
        Thread sendThread5 = new Thread(new Runnable() {
            @Override
            public void run() {
                BinaryFrame binaryFrame = new BinaryFrame();
                binaryFrame.setPayload(ByteBuffer.wrap(bts));
                WebSocketImpl impl = (WebSocketImpl) wsgInteractClient5.getConnection();
                List<ByteBuffer> buffers = new ArrayList<>();
                buffers.add(impl.createEncodedBinaryFrame(binaryFrame));
                for(int i=0; i < 10000*200; i++) {
                    impl.sendEncodedBinaryFrames(buffers);
                }
            }
        });
        sendThread5.start();
        Thread sendThread6 = new Thread(new Runnable() {
            @Override
            public void run() {
                BinaryFrame binaryFrame = new BinaryFrame();
                binaryFrame.setPayload(ByteBuffer.wrap(bts));
                WebSocketImpl impl = (WebSocketImpl) wsgInteractClient6.getConnection();
                List<ByteBuffer> buffers = new ArrayList<>();
                buffers.add(impl.createEncodedBinaryFrame(binaryFrame));
                for(int i=0; i < 10000*200; i++) {
                    impl.sendEncodedBinaryFrames(buffers);
                }
            }
        });
        sendThread6.start();
        //去掉mask对性能影响，直接写编码好的数据
        TextMessage text = new TextMessage();
        text.setWsgId(wsgId2);
        text.setPort("9001");
        text.setConnId(connId);
        text.setMsg("#start_");

        wsgInteractClient.send(protocol.packText(text).toNoneShareBuffer());
        WebSocketImpl impl = (WebSocketImpl) wsgInteractClient.getConnection();
        BinaryFrame binaryFrame = new BinaryFrame();
        binaryFrame.setPayload(ByteBuffer.wrap(bts));
        List<ByteBuffer> buffers = new ArrayList<>();
        buffers.add(impl.createEncodedBinaryFrame(binaryFrame));
        for(int i=0; i < 10000*200; i++) {
            impl.sendEncodedBinaryFrames(buffers);
        }
        sendThread.join();
        sendThread3.join();
        sendThread4.join();
        sendThread5.join();
        sendThread6.join();
        text.setMsg("#end_");
        wsgInteractClient.send(protocol.packText(text).toNoneShareBuffer());
        System.gc();
        System.gc();
        System.out.println("server send message end " + System.currentTimeMillis());
        System.out.println("server send message end " + (System.currentTimeMillis() - start));
    }
}
