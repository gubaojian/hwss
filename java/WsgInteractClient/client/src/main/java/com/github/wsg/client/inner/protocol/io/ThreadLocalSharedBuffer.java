package com.github.wsg.client.inner.protocol.io;

public class ThreadLocalSharedBuffer {
    private byte[] sharedBuffer;
    private int offset;
    private int length;
    private boolean isSharedBufferInThreadLocal;

    private ThreadLocalSharedBuffer(byte[] buffer,
                                    int offset,
                                    int length,
                                    boolean fromThreadLocal) {
        this.sharedBuffer = buffer;
        this.offset = offset;
        this.length = length;
        this.isSharedBufferInThreadLocal = fromThreadLocal;
    }

    public static ThreadLocalSharedBuffer createNoneSharedBuffer(byte[] bytes) {
        return new ThreadLocalSharedBuffer(bytes,0, bytes.length, false);
    }

    public static ThreadLocalSharedBuffer createSharedBuffer(byte[] buffer,
                                                             int offset,
                                                             int length) {
        return new ThreadLocalSharedBuffer(buffer, offset, length, true);
    }

    public byte[] getSharedBuffer() {
        return sharedBuffer;
    }

    public int getOffset() {
        return offset;
    }

    public int getLength() {
        return length;
    }

    public final byte[] toNoneShareBuffer() {
        if (isSharedBufferInThreadLocal) {
            byte[] bts = new byte[length];
            System.arraycopy(sharedBuffer, offset, bts, 0, length);
            this.sharedBuffer = bts;
            this.offset = 0;
            this.length = bts.length;
            isSharedBufferInThreadLocal = false;
            return bts;
        } else {
            return  sharedBuffer;
        }
    }
    
}
