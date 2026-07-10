import React from 'react'
import { Routes, Route, Link } from 'react-router-dom'

function Home() {
  return (
    <div>
      <h1>🏠 Home</h1>
      <p>Welcome to the GitHub Pages Deploy Flow template.</p>
      <p>This app demonstrates SPA routing with React Router on GitHub Pages.</p>
    </div>
  )
}

function About() {
  return (
    <div>
      <h1>ℹ️ About</h1>
      <p>This template automates React + Vite deployment to GitHub Pages.</p>
      <p>Features: concurrency control, SPA fallback, conditional base path.</p>
    </div>
  )
}

function App() {
  return (
    <div className="container">
      <header>
        <h1>GitHub Pages Deploy Flow</h1>
        <nav>
          <Link to="/">Home</Link> | <Link to="/about">About</Link>
        </nav>
        <hr />
      </header>
      <main>
        <Routes>
          <Route path="/" element={<Home />} />
          <Route path="/about" element={<About />} />
        </Routes>
      </main>
      <footer>
        <p>🚀 Deployed via GitHub Actions – peaceiris/actions-gh-pages</p>
      </footer>
    </div>
  )
}

export default App
