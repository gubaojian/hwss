package com.github.wsg.client.test.admin;

import org.java_websocket.exceptions.InvalidDataException;
import org.java_websocket.framing.TextFrame;
import org.java_websocket.util.Charsetfunctions;

import java.nio.ByteBuffer;

/**
 * for client mode only， json is also utf-8. just skip valid。
 * */
public class FastUtf8TextFrame extends TextFrame {

    @Override
    public void isValid() throws InvalidDataException {
        //skip utf-8 valid.
    }

    public static  FastUtf8TextFrame createUtf8TextFrame(String utf8Message){
        FastUtf8TextFrame  frame = new FastUtf8TextFrame();
        frame.setPayload(ByteBuffer.wrap(Charsetfunctions.utf8Bytes(utf8Message)));
        frame.setTransferemasked(true); //mask client
        return frame;
    }
}

