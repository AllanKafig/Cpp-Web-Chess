export default {
    paths: {
        config: import.meta.url,
        // Mount the backend so Docker can also read the shared engine sources.
        base: '..',
        output: 'dist',
        native: ['src'],
    },
};
