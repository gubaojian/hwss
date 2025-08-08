package com.github.wsg.client.test.ratetest;

public class RateLimit {
    private final long limitRate;
    private final long checkIntervalCount = 1000;
    private long lastTime = System.currentTimeMillis();
    private long currentRate = 0;
    private long currentCheckIntervalCount = 0;

    public RateLimit(long limitRate) {
        this.limitRate = limitRate;
    }

    public void limit() throws InterruptedException {
        currentRate++;
        currentCheckIntervalCount++;
        if (currentCheckIntervalCount > checkIntervalCount) {
            if (System.currentTimeMillis() - lastTime >= 1000) {
                currentRate = 0;
                lastTime = System.currentTimeMillis();
            }
            currentCheckIntervalCount = 0;
        }
        if (currentRate > limitRate) {
            if (System.currentTimeMillis() - lastTime >= 1000) {
                currentRate = 0;
                lastTime = System.currentTimeMillis();
            }
            if (currentRate > limitRate) {
                Thread.sleep(1);
            }
        }
    }
}
